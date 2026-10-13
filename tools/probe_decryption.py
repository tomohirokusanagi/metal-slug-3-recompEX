"""Learns how MAME turns a cartridge's ROM files into its memory regions, by black-box probing.

MAME is used as an oracle, not as a source: synthetic ROM files with known patterns (never game
data) are loaded into MAME's `mslug3` driver, the regions it builds are dumped right after start
(tools/mame/dump_region.lua) and the transformation is deduced from the patterns. No MAME code is
read or copied.

Usage:
    python tools/probe_decryption.py program|graphics --base SET_DIR --work DIR [--mame EXE]

program: the 68000 program (`256-pg1.p1` + `256-pg2.p2`, 8 MB, 16-bit words) -> region
  `:cslot1:maincpu` (9 MB). Saved to <work>/program_map.npz.
graphics: the sprite ROMs (`256-c1.c1`...`256-c8.c8`, 64 MB, bytes in region order: even bytes
  from the odd C ROMs, odd bytes from the even ones) -> regions `:cslot1:sprites` (64 MB) and
  `:cslot1:fixed` (512 KB, which MAME derives from the sprite ROMs). Saved to
  <work>/sprites_map.npz and <work>/fixed_map.npz.

Model (checked on every probe; the tool stops if any output breaks it): every output unit
(word or byte) is either a constant, or pi_i(input unit sigma(i)) XOR c(i), where sigma is an
address map and pi_i a permutation of the unit's bits (the same for every i in the program,
possibly different per output in the graphics). Probes: all zero, all ones, one probe per address
bit (unit j all ones when bit k of j is set) and one probe per data bit (every unit = 1 << b).
For the graphics, a GF(2) linearity check with random inputs runs first.

SET_DIR holds a complete `mslug3` + `neogeo` set (any contents) for the files that are not
probed; the probe files go in a folder that comes first in -rompath.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np

MB = 1 << 20
REPO = Path(__file__).resolve().parents[1]
LUA = REPO / "tools" / "mame" / "dump_region.lua"


def run_mame(mame: Path, rompath: list[Path], work: Path, regions: dict[str, Path]) -> None:
    nv = work / "nvram"
    shutil.rmtree(nv, ignore_errors=True)
    nv.mkdir(parents=True)
    for p in regions.values():
        p.unlink(missing_ok=True)
    env = dict(os.environ, PD_REGIONS=";".join(f"{t}={p}" for t, p in regions.items()))
    r = subprocess.run([str(mame), "mslug3", "-bios", "us", "-rompath", ";".join(map(str, rompath)),
                        "-nvram_directory", str(nv), "-cfg_directory", str(nv), "-skip_gameinfo",
                        "-video", "none", "-sound", "none", "-seconds_to_run", "1",
                        "-autoboot_script", str(LUA)],
                       cwd=mame.parent, env=env, capture_output=True, text=True)
    for p in regions.values():
        if not p.is_file():
            sys.exit(f"MAME did not dump {p}:\n{r.stdout}\n{r.stderr}")


class Target:
    """What is probed: how to write an input image as ROM files and which regions to dump."""

    def __init__(self, name: str, size: int, dtype: str, write, regions: dict[str, str]):
        self.name, self.size, self.dtype, self.write, self.regions = name, size, dtype, write, regions
        self.units = size // np.dtype(dtype).itemsize
        self.bits = np.dtype(dtype).itemsize * 8


def write_program(folder: Path, image: np.ndarray) -> None:
    b = image.astype("<u2").tobytes()
    (folder / "256-pg1.p1").write_bytes(b[:4 * MB])
    (folder / "256-pg2.p2").write_bytes(b[4 * MB:])


def write_graphics(folder: Path, image: np.ndarray) -> None:
    r = image.reshape(4, 16 * MB)
    for k in range(4):
        (folder / f"256-c{2 * k + 1}.c{2 * k + 1}").write_bytes(r[k, 0::2].tobytes())
        (folder / f"256-c{2 * k + 2}.c{2 * k + 2}").write_bytes(r[k, 1::2].tobytes())


TARGETS = {
    "program": lambda: Target("program", 8 * MB, "<u2", write_program,
                              {":cslot1:maincpu": "program"}),
    "graphics": lambda: Target("graphics", 64 * MB, "u1", write_graphics,
                               {":cslot1:sprites": "sprites", ":cslot1:fixed": "fixed"}),
}


def run_probe(t: Target, name: str, image: np.ndarray, mame: Path, base: Path, work: Path) -> dict[str, np.ndarray]:
    pdir = work / f"probe_{name}"
    (pdir / "mslug3").mkdir(parents=True, exist_ok=True)
    t.write(pdir / "mslug3", image)
    dumps = {tag: work / f"{label}_{name}.bin" for tag, label in t.regions.items()}
    run_mame(mame, [pdir, base], work, dumps)
    shutil.rmtree(pdir)
    out = {}
    for tag, label in t.regions.items():
        out[label] = np.frombuffer(dumps[tag].read_bytes(), t.dtype)
        dumps[tag].unlink()
    print(f"probe {name}: done", flush=True)
    return out


def learn(t: Target, mame: Path, base: Path, work: Path) -> None:
    full = (1 << t.bits) - 1
    j = np.arange(t.units, dtype=np.uint32)
    probe = lambda name, image: run_probe(t, name, image.astype(t.dtype), mame, base, work)
    zero = probe("zero", np.zeros(t.units, np.uint32))
    ones = probe("ones", np.full(t.units, full, np.uint32))

    if t.name == "graphics":
        rng = np.random.default_rng(2026)
        a = rng.integers(0, full + 1, t.units, dtype=np.uint32)
        b = rng.integers(0, full + 1, t.units, dtype=np.uint32)
        fa, fb, fab = probe("rand_a", a), probe("rand_b", b), probe("rand_ab", a ^ b)
        for label in zero:
            bad = np.count_nonzero(fa[label] ^ fb[label] ^ fab[label] ^ zero[label])
            print(f"{label}: GF(2) linearity, {bad} bytes break it")
            if bad:
                sys.exit("model broken: not affine")

    const, sigma, pi = {}, {}, {}
    for label in zero:
        o0, o1 = zero[label], ones[label]
        const[label] = o0 == o1
        if not np.all((o0 ^ o1)[~const[label]] == full):
            sys.exit(f"{label}: model broken, some units depend on the input but not as a bit permutation")
        sigma[label] = np.zeros(o0.size, np.int32)
        pi[label] = np.full((o0.size, t.bits), -1, np.int8)   # pi[i, b] = output bit of input bit b

    nbits = (t.units - 1).bit_length()
    for k in range(nbits):
        out = probe(f"bit{k:02d}", np.where((j >> k) & 1, full, 0))
        for label in zero:
            d = out[label] ^ zero[label]
            if not np.all((d == 0) | (d == full)):
                sys.exit(f"{label}: model broken at address bit {k}")
            sigma[label] |= (d == full).astype(np.int32) << k
    for b in range(t.bits):
        out = probe(f"data{b:02d}", np.full(t.units, 1 << b, np.uint32))
        for label in zero:
            c = const[label]
            d = (out[label] ^ zero[label])[~c].astype(np.uint32)
            if not np.all((d != 0) & ((d & (d - 1)) == 0)):
                sys.exit(f"{label}: model broken, data bit {b} does not give single bits")
            pi[label][~c, b] = np.log2(d).astype(np.int8)

    for label in zero:
        o0, c, s, p = zero[label], const[label], sigma[label], pi[label]
        s[c] = -1
        rows = p[~c]
        if not np.all(np.sort(rows, axis=1) == np.arange(t.bits)):
            sys.exit(f"{label}: model broken, the data map is not a permutation")
        distinct = np.unique(rows, axis=0)
        np.savez_compressed(work / f"{label}_map.npz", sigma=s, pi=p, xor=o0, const=c)

        used = np.unique(s[~c])
        xor_units = int(np.count_nonzero(o0[~c]))
        print(f"{label}: {o0.size} output units, {int(c.sum())} constant, "
              f"{int((~c).sum())} from the input; {used.size} distinct input units of {t.units}")
        print(f"{label}: {len(distinct)} distinct data permutations; XOR on {xor_units} units")
        for row in distinct[:4]:
            print("   " + " ".join(f"{b}->{row[b]}" for b in range(t.bits)))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("what", choices=sorted(TARGETS))
    ap.add_argument("--base", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    pd_tools = os.environ.get("PD_TOOLS")
    ap.add_argument("--mame", type=Path, default=Path(pd_tools, "mame", "mame.exe") if pd_tools else None)
    a = ap.parse_args()
    if not a.mame:
        ap.error("activate the environment (env.ps1) or pass --mame")
    a.work.mkdir(parents=True, exist_ok=True)
    learn(TARGETS[a.what](), a.mame, a.base.resolve(), a.work.resolve())
    return 0


if __name__ == "__main__":
    sys.exit(main())
