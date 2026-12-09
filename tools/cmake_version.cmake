# Minimum CMake for the build (glslang asks for 3.27); build.bat runs
# it with cmake -P to check the cmake.exe it found, and it fails when that
# one is older
cmake_minimum_required(VERSION 3.27)
