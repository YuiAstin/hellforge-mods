# Anim Log Probe as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(anim_log_probe C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(anim_log_probe src/anim_log_probe.c)
