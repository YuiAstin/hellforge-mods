# Faction Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(black_hole_grenade C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(black_hole_grenade src/black_hole_grenade.c)
