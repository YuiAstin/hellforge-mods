# AI Compare Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(ai_compare_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(ai_compare_probe src/ai_compare_probe.c)
