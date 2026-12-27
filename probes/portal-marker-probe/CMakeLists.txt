# Portal Marker Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(portal_marker_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(portal_marker_probe src/portal_marker_probe.c)
