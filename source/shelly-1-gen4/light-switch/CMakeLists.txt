# CMake needs cmake_minimum_required() and project() in this file. Everything
# else is shared, in source/common.
cmake_minimum_required(VERSION 3.5)

set(PROJECT_VER "2.2.0")
set(PROJECT_VER_NUMBER 131584)

include("${CMAKE_CURRENT_LIST_DIR}/../../common/project.cmake")
project(light-switch)
include("${CMAKE_CURRENT_LIST_DIR}/../../common/project_options.cmake")
