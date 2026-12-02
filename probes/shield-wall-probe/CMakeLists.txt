# Shield Wall Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(shield_wall_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(shield_wall_probe src/shield_wall_probe.c)
