# Exe Dump Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(exe_dump_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(exe_dump_probe src/exe_dump_probe.c)
