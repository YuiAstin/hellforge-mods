# Thunderstorm Weather as a CMake project (for IDEs). HellForge builds it by itself from src/ before each session.
cmake_minimum_required(VERSION 3.25)
project(thunderstorm_weather C)
include(../../app/sdk/cmake/HellForgeMod.cmake)

hellforge_add_mod(thunderstorm_weather src/thunderstorm_weather.c)
