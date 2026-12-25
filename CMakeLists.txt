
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
    src/NameResolver.cpp
    src/SymbolQuery.cpp
)

target_include_directories(bminor PRIVATE include)

target_compile_options(bminor PRIVATE -Wall -Wextra -Wpedantic)

# ---- semantic (symbol table / scopes / name resolution) unit tests ----
# Run with:  ctest --output-on-failure
enable_testing()

add_executable(semantic_tests
    test/semantic_tests.cpp
    src/Lexer.cpp
    src/Parser.cpp
    src/AST.cpp
    src/NameResolver.cpp
    src/SymbolQuery.cpp
)

target_include_directories(semantic_tests PRIVATE include)
target_compile_options(semantic_tests PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(semantic_tests PRIVATE
    BMINOR_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test")

add_test(NAME semantic_unit_tests COMMAND semantic_tests)
