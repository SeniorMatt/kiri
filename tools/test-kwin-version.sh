#!/bin/sh
# Test of the check that keeps the effects out of a KWin they were not built for (effect-cpp/common/KwinVersion.h).
# Needs the Qt6 development files (the effects' build container has them). Run: sh tools/test-kwin-version.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/CMakeLists.txt" <<CM
cmake_minimum_required(VERSION 3.16)
project(kwin_version_test CXX)
find_package(Qt6 REQUIRED COMPONENTS Core)
set(CMAKE_CXX_STANDARD 20)
add_executable(t $here/test/kwin_version_test.cpp)
target_include_directories(t PRIVATE $here/../effect-cpp/common)
target_link_libraries(t Qt6::Core)
CM
cmake -S "$tmp" -B "$tmp/b" >/dev/null
cmake --build "$tmp/b" -j4 >/dev/null
"$tmp/b/t"
