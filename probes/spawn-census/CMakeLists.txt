# Spawn Census as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(spawn_census C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(spawn_census src/spawn_census.c)
