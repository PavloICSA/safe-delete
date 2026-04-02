cmake_minimum_required(VERSION 3.15)
project(safe-delete CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


add_executable(safe-rm
    src/main.cpp
    src/trash_manager.cpp
    src/utils.cpp
)

target_compile_options(safe-rm PRIVATE 
    -O2 
    -Wall 
    -Wextra 
    -Werror 
    -pedantic
    -std=c++17
)
