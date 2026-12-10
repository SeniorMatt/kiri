#!/bin/sh
# Test of which pointerBinds entries take Mod+middle from the drag (tools/test/pointer_grab_test.cpp). Needs the KWin,
# KF6 Config and Qt6 development files (the effects' build container has them). Run: sh tools/test-pointer-grab.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/CMakeLists.txt" <<CM
cmake_minimum_required(VERSION 3.16)
project(pointer_grab_test CXX)
find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH \${ECM_MODULE_PATH})
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 REQUIRED COMPONENTS Config CoreAddons)
find_package(KWin REQUIRED COMPONENTS kwineffects)
find_package(epoxy REQUIRED)
set(CMAKE_CXX_STANDARD 20)
add_executable(t $here/test/pointer_grab_test.cpp)
target_include_directories(t PRIVATE $here/../effect-cpp/common)
target_link_libraries(t Qt6::Gui KF6::ConfigCore KWin::kwin)
CM
cmake -S "$tmp" -B "$tmp/b" >/dev/null
cmake --build "$tmp/b" -j4 >/dev/null
"$tmp/b/t"
