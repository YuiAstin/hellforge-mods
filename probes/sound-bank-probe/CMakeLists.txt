# Sound Bank Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(sound_bank_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(sound_bank_probe src/sound_bank_probe.c)
