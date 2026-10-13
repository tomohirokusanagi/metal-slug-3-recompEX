# Lockstep of the recompiled program (P1 + BIOS) against Musashi from reset, on Metal Slug X (the
# regression target: its machine model has the Metal Slug X cartridge). Uses recompiled_mslugx.

if(NOT PD_HAVE_MSLUGX OR NOT PD_HAVE_PROGRAM_mslugx)
    message(STATUS "Lockstep disabled: the recompiled program is missing")
    return()
endif()

add_executable(lockstep lockstep.c machine.c bus.c musashi_ref.c)
target_include_directories(lockstep PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src/cpu)
target_link_libraries(lockstep PRIVATE recompiled_mslugx)

add_test(NAME lockstep_reset
         COMMAND lockstep ${PD_MSX_ROMS}/mslugx_game_m68k ${PD_MSX_ROMS}/mslugx_bios_m68k 20000000)
set_tests_properties(lockstep_reset PROPERTIES LABELS mslugx)

# From a real game state (MAME dump at frame 4000 of the user's recording).
if(EXISTS "${PD_MSX_ANALYSIS}/state_f4000.bin")
    add_test(NAME lockstep_game
             COMMAND lockstep ${PD_MSX_ROMS}/mslugx_game_m68k ${PD_MSX_ROMS}/mslugx_bios_m68k 120000000
                     ${PD_MSX_ANALYSIS}/state_f4000.bin)
    set_tests_properties(lockstep_game PROPERTIES LABELS mslugx)
endif()
