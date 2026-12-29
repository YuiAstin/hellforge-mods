# Gehenna Dungeon as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(gehenna_dungeon C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(gehenna_dungeon src/gehenna_dungeon.c)
