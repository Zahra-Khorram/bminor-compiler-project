#include "Lexer.h"
#include "Parser.h"
#include "TypeChecker.h"

#include <cassert>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_map>

using TypeMap = std::unordered_map<std::string, Type>;

static std::size_t checkSource(
    const std::string& source,
    const TypeMap& symbolTypes = {}
) {
    Lexer lexer(source, "type_test.bminor");
    auto tokens = lexer.tokenize();

    assert(lexer.getErrors().empty());

    Parser parser(tokens);
    auto ast = parser.parseProgram();

    if (parser.hasErrors()) {
        parser.printErrors();
        assert(false && "Test source has parser errors");
    }

    TypeChecker checker(
        [&symbolTypes](const Node& node) -> std::optional<Type> {
            auto it = symbolTypes.find(node.text);
            if (it == symbolTypes.end()) return std::nullopt;
            return it->second;
        }
    );

    checker.check(*ast);

    for (const auto& diagnostic : checker.getDiagnostics()) {
        std::cerr << diagnostic.line << ":" << diagnostic.column
                  << ": " << diagnostic.message << '\n';
    }

    return checker.getDiagnostics().size();
}

static std::string functionBody(const std::string& body) {
    return "main: function integer() = { " + body + " return 0; }";
}

int main() {
    // Valid arithmetic and integer declaration.
    assert(checkSource(
        functionBody("x: integer = 1 + 2 * 3; ")
    ) == 0);

    // Invalid initializer type.
    assert(checkSource(
        functionBody("x: integer = true; ")
    ) > 0);

    // Arithmetic operators require integer operands.
    assert(checkSource(
        functionBody("x: integer = true + 1; ")
    ) > 0);

    // Conditions must be boolean.
    assert(checkSource(
        functionBody("if (1) ; ")
    ) > 0);

    // Function argument type mismatch.
    TypeMap functions;
    functions.emplace(
        "f",
        Type::makeFunction(
            Type(TypeKind::Integer),
            {Type(TypeKind::Integer)}
        )
    );

    assert(checkSource(
        functionBody("x: integer = f(true); "),
        functions
    ) > 0);

    // Array literal elements must have compatible types.
    assert(checkSource(
        functionBody("a: array [] integer = {1, true}; ")
    ) > 0);

    // Void variables must be rejected, even without an initializer.
    assert(checkSource(
        functionBody("x: void; ")
    ) > 0);

    // Postfix operators require an assignable integer operand.
    assert(checkSource(
        functionBody("1++; ")
    ) > 0);


    // A void function may return without a value.
    assert(checkSource(
        "f: function void() = { return; }"
    ) == 0);
    // Integer parameters are valid.
    assert(checkSource(
        "f: function integer(x: integer);"
    ) == 0);

    // Void parameters are invalid.
    assert(checkSource(
        "f: function integer(x: void);"
    ) > 0);
    // Arrays with unspecified size are valid.
    assert(checkSource(
        functionBody("a: array [] integer; ")
    ) == 0);

    // Arrays with a positive fixed size are valid.
    assert(checkSource(
        functionBody("a: array [5] integer; ")
    ) == 0);
    // Arrays cannot have void elements.
    assert(checkSource(
        functionBody("a: array [] void; ")
    ) > 0);

    // Parameters cannot have arrays of void elements.
    assert(checkSource(
        "f: function integer(x: array [] void);"
    ) > 0);
    // Void is a valid function return type.
    assert(checkSource(
        "f: function void();"
    ) == 0);

    // Functions cannot return arrays whose element type is void.
    assert(checkSource(
        "f: function array [] void();"
    ) > 0);
    // Function parameters may themselves have void return types.
    assert(checkSource(
        "f: function integer(callback: function void(x: integer));"
    ) == 0);
    // Non-void functions must return a value.
    assert(checkSource(
        "f: function integer() = { x: integer = 1; }"
    ) > 0);

    // A direct return satisfies the return requirement.
    assert(checkSource(
        "f: function integer() = { return 1; }"
    ) == 0);

    // Both branches of an if-else must return.
    TypeMap booleanParameters;
    booleanParameters.emplace("x", Type(TypeKind::Boolean));

    assert(checkSource(
        "f: function integer(x: boolean) = { if (x) return 1; else return 2; }",
        booleanParameters
    ) == 0);

    // An if without an else does not guarantee a return.
    assert(checkSource(
        "f: function integer(x: boolean) = { if (x) return 1; }",
        booleanParameters
    ) > 0);
    // Calling a void function as a standalone statement is valid.
    TypeMap voidFunctions;
    voidFunctions.emplace(
        "f",
        Type::makeFunction(Type(TypeKind::Void), {})
    );

    assert(checkSource(
        functionBody("f(); "),
        voidFunctions
    ) == 0);

    // A void function call cannot initialize a value variable.
    assert(checkSource(
        functionBody("x: integer = f(); "),
        voidFunctions
    ) > 0);
    // Equality is valid for matching scalar types.
    assert(checkSource(
        functionBody("a: boolean = true == false; ")
    ) == 0);

    assert(checkSource(
        functionBody("b: boolean = 'x' == 'y'; ")
    ) == 0);

    assert(checkSource(
        functionBody("b: boolean = \"x\" != \"y\"; ")
    ) == 0);

    // Equality between different types is invalid.
    assert(checkSource(
        functionBody("a: boolean = 1 == true; ")
    ) > 0);

    // Equality on arrays is invalid.
    TypeMap arraySymbols;
    arraySymbols.emplace(
        "a",
        Type::makeArray(Type(TypeKind::Integer), 2)
    );
    assert(checkSource(
        functionBody("a: array [2] integer; b: boolean = a == a; "),
        arraySymbols
    ) > 0);

    // Equality on void expressions is invalid.
    voidFunctions.emplace(
        "f",
        Type::makeFunction(Type(TypeKind::Void), {})
    );
    assert(checkSource(
        functionBody("b: boolean = f() == f(); "),
        voidFunctions
    ) > 0);
    // Error types must not produce cascading diagnostics.
    assert(checkSource(
        functionBody("x: integer = missing + 1; ")
    ) == 1);

    assert(checkSource(
        functionBody("if (missing) ; ")
    ) == 1);

    assert(checkSource(
        functionBody("x: integer = -missing; ")
    ) == 1);

    assert(checkSource(
        functionBody("x: boolean = !missing; ")
    ) == 1);

    assert(checkSource(
        functionBody("missing++; ")
    ) == 1);

    assert(checkSource(
        functionBody("x: integer = missing[0]; ")
    ) == 1);

    assert(checkSource(
        functionBody("x: integer = missing(1); ")
    ) == 1);
    // Assignment to array elements.
    TypeMap indexedArrays;
    indexedArrays.emplace(
        "a",
        Type::makeArray(Type(TypeKind::Integer), 3)
    );

    assert(checkSource(
        functionBody("a: array [3] integer; a[0] = 42; "),
        indexedArrays
    ) == 0);

    assert(checkSource(
        functionBody("a: array [3] integer; a[0] = true; "),
        indexedArrays
    ) > 0);


    std::cout << "All TypeChecker tests passed.\n";
    return 0;
}






