cmake_minimum_required(VERSION 3.10)
project(BMinorFrontEnd CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(bminor
    main.cpp Lexer.cpp Parser.cpp AST.cpp Highlighter.cpp)

target_compile_options(bminor PRIVATE -Wall -Wextra -Wpedantic)
