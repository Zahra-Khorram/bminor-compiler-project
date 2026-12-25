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
    src/Type.cpp
    src/TypeChecker.cpp
    src/CompletionContext.cpp
    src/CompletionEngine.cpp
    src/CompletionService.cpp
    src/NameResolver.cpp
    src/SymbolQuery.cpp
)

target_include_directories(bminor PRIVATE include)
target_compile_options(bminor PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)

if(BUILD_TESTING)

    add_executable(type_tests
        test/unit/type_tests.cpp
        src/Type.cpp
        src/TypeChecker.cpp
    )
    target_include_directories(type_tests PRIVATE include)
    target_compile_options(type_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME type_tests COMMAND type_tests)

    add_executable(integration_tests
        test/integration/integration_tests.cpp
    )
    target_compile_options(integration_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(
        NAME integration_tests
        COMMAND integration_tests
            "$<TARGET_FILE:bminor>"
            "${CMAKE_CURRENT_SOURCE_DIR}/test"
    )

    add_executable(type_checker_tests
        test/unit/type_checker_tests.cpp
        src/Lexer.cpp
        src/Parser.cpp
        src/AST.cpp
        src/Type.cpp
        src/TypeChecker.cpp
    )
    target_include_directories(type_checker_tests PRIVATE include)
    target_compile_options(type_checker_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME type_checker_tests COMMAND type_checker_tests)

    add_executable(completion_context_tests
        test/unit/completion_context_tests.cpp
        src/CompletionContext.cpp
        src/Lexer.cpp
    )
    target_include_directories(completion_context_tests PRIVATE include)
    target_compile_options(completion_context_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME completion_context_tests COMMAND completion_context_tests)

    add_executable(completion_engine_tests
        test/unit/completion_engine_tests.cpp
        src/CompletionEngine.cpp
    )
    target_include_directories(completion_engine_tests PRIVATE include)
    target_compile_options(completion_engine_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME completion_engine_tests COMMAND completion_engine_tests)

    add_executable(completion_service_tests
        test/unit/completion_service_tests.cpp
        src/CompletionService.cpp
        src/CompletionContext.cpp
        src/CompletionEngine.cpp
        src/Lexer.cpp
        src/Parser.cpp
        src/AST.cpp
        src/Type.cpp
        src/NameResolver.cpp
        src/SymbolQuery.cpp
    )
    target_include_directories(completion_service_tests PRIVATE include)
    target_compile_options(completion_service_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME completion_service_tests COMMAND completion_service_tests)

    add_executable(semantic_tests
        test/semantic_tests.cpp
        src/Lexer.cpp
        src/Parser.cpp
        src/AST.cpp
        src/Type.cpp
        src/NameResolver.cpp
        src/SymbolQuery.cpp
    )
    target_include_directories(semantic_tests PRIVATE include)
    target_compile_options(semantic_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(semantic_tests PRIVATE
        BMINOR_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/test"
    )
    add_test(NAME semantic_unit_tests COMMAND semantic_tests)

endif()
