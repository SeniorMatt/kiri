#!/bin/sh
# Test of the settings page's handling of "key1_<action>=none" (tools/test/config_none_test.cpp). Needs the KF6/Qt6
# development files (the effects' build container has them). Run: sh tools/test-config-none.sh
set -e
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/CMakeLists.txt" <<CM
cmake_minimum_required(VERSION 3.16)
project(config_none_test CXX)
find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH \${ECM_MODULE_PATH})
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(KF6Config REQUIRED)
find_package(KF6 REQUIRED COMPONENTS ConfigWidgets GlobalAccel XmlGui)
set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_STANDARD 20)
add_executable(t $here/test/config_none_test.cpp)
target_include_directories(t PRIVATE $here/../effect-cpp/config)
target_link_libraries(t Qt6::Widgets KF6::ConfigWidgets KF6::ConfigGui KF6::ConfigCore KF6::GlobalAccel KF6::XmlGui)
CM
cmake -S "$tmp" -B "$tmp/b" >/dev/null
cmake --build "$tmp/b" -j4 >/dev/null
"$tmp/b/t"
