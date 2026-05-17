cmake_minimum_required(VERSION 3.10)

project(MeuProjeto VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(compalloc
        src/main.cpp
        src/menu/Menu.cpp
        src/parser/Parser.cpp
        src/allocation/RegisterAllocator.cpp
        src/output/Output.cpp
)