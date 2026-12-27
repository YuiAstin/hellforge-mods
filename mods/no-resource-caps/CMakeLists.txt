# No Resource Caps as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(no_resource_caps C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(no_resource_caps src/no_resource_caps.c)
