
cmake_minimum_required(VERSION 3.10)
project(BMinorFrontEnd CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(bminor
    src/main.cpp
    src/Lexer.cpp
    src/Parser.cpp
    src/AST.cpp
    src/Highlighter.cpp
)

target_include_directories(bminor PRIVATE include)

target_compile_options(bminor PRIVATE -Wall -Wextra -Wpedantic)
