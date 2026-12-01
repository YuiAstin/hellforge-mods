# Lock-on & Stim Test as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(lock_stim_test C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(lock_stim_test src/lock_stim_test.c)
