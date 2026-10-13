# Third parties

## Libraries used by the port's tools

Each library is listed with its version, origin, license and how it is used. Libraries copied
into the port's code (from the Metal Slug X port: Musashi, z80.h, ymfm) are added here, with
their license files, in the phase that imports them.

| Library | Version | Origin | License | Use |
|---|---|---|---|---|
| Capstone | 5.0.7 | PyPI (`capstone`), github.com/capstone-engine/capstone | BSD-3-Clause | 68000 instruction decoder in the analysis tools. Not linked into the port. |
| NumPy | 2.5.4 | PyPI (`numpy`) | BSD-3-Clause | Graphics format conversion in the ROM tools. Not linked into the port. |

## Environment tools (not distributed with the repo)

The installer (`setup/setup.ps1`) downloads them into `tools\` from their official sources
(shared with the Metal Slug X port). Only SDL3 and llvm-mingw's runtime will end up in a
release; the rest are only used for building and analysis.

| Tool | License | Use |
|---|---|---|
| SDL3 | zlib | Runtime window, input and audio. |
| llvm-mingw | Apache-2.0 with LLVM exception, plus the mingw-w64 components | C compiler. |
| CMake | BSD-3-Clause | Build |
| Ninja | Apache-2.0 | Build |
| Python (CPython) | PSF-2.0 | Analysis tools |
| Eclipse Temurin JDK 21 | GPL-2.0 with Classpath Exception | Required by Ghidra |
| Ghidra | Apache-2.0 | Disassembly and analysis |
| MAME | GPL-2.0+ (the project as a whole) | Oracle and debugger. Its source code is used only as hardware documentation reference and is never copied. |
| 7-Zip | LGPL-2.1 with unRAR restriction | Decompression |
| ImHex | GPL-2.0 | Hex editor |
| MinGit (Git for Windows) | GPL-2.0 | Version control |
| GitHub CLI | MIT | Publishing (repository and releases) |
