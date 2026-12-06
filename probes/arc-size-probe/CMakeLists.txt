# Arc Size Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(arc_size_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(arc_size_probe src/arc_size_probe.c)
