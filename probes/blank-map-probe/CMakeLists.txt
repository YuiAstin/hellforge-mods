# Blank Map Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(blank_map_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(blank_map_probe src/blank_map_probe.c)
