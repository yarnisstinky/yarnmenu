cmake_minimum_required(VERSION 3.18)
project(yarnsmenu CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# Dobby = inline hooking library, fetched at configure time
include(FetchContent)
set(DOBBY_GENERATE_SHARED OFF CACHE BOOL "" FORCE)
FetchContent_Declare(dobby GIT_REPOSITORY https://github.com/jmpews/Dobby.git GIT_TAG master)
FetchContent_MakeAvailable(dobby)

add_library(yarnsmenu SHARED src/main.cpp)
target_link_libraries(yarnsmenu dobby log dl)
