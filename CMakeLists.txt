cmake_minimum_required(VERSION 3.20)

project(project LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include_directories(
    /usr/local/include
    /usr/include/oracle/23/client64
)

link_directories(
    /usr/local/lib
    /usr/lib/oracle/23/client64/lib
)

add_subdirectory(public)
add_subdirectory(tools/cpp)
add_subdirectory(idc/cpp)
