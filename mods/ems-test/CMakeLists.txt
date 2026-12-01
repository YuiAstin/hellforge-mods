# EMS Mortar Test as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(ems_test C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(ems_test src/ems_test.c)
