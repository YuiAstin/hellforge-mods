# Low Gravity as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(low_gravity C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(low_gravity src/low_gravity.c)
