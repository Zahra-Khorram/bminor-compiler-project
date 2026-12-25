
#include "Type.h"

#include <iostream>
#include <string>

int passed = 0;
int failed = 0;

void test(const std::string& name, bool condition) {
    if (condition) {
        ++passed;
        std::cout << "[PASS] " << name << '\n';
    } else {
        ++failed;
        std::cout << "[FAIL] " << name << '\n';
    }
}

void testSameType() {
    Type integer(TypeKind::Integer);
    Type boolean(TypeKind::Boolean);
    Type character(TypeKind::Char);
    Type string(TypeKind::String);

    test("Same atomic types",
         sameType(integer, Type(TypeKind::Integer)));

    test("Different atomic types",
         !sameType(integer, boolean));

    test("Different non-integer atomic types",
         !sameType(character, string));

    Type array1 = Type::makeArray(integer, 10);
    Type array2 = Type::makeArray(integer, 20);
    Type array3 = Type::makeArray(boolean, 10);

    test("Arrays with same element type and different sizes",
         sameType(array1, array2));

    test("Arrays with different element types",
         !sameType(array1, array3));

    Type nested1 = Type::makeArray(
        Type::makeArray(integer, 5), 3
    );
    Type nested2 = Type::makeArray(
        Type::makeArray(integer, 8), 7
    );
    Type nested3 = Type::makeArray(
        Type::makeArray(boolean, 5), 3
    );

    test("Nested arrays are compared recursively",
         sameType(nested1, nested2));

    test("Nested arrays with different element types",
         !sameType(nested1, nested3));

    Type function1 = Type::makeFunction(
        boolean, {integer, character}
    );
    Type function2 = Type::makeFunction(
        boolean, {integer, character}
    );
    Type function3 = Type::makeFunction(
        integer, {integer, character}
    );
    Type function4 = Type::makeFunction(
        boolean, {integer}
    );
    Type function5 = Type::makeFunction(
        boolean, {integer, boolean}
    );

    test("Identical function types",
         sameType(function1, function2));

    test("Functions with different return types",
         !sameType(function1, function3));

    test("Functions with different parameter counts",
         !sameType(function1, function4));

    test("Functions with different parameter types",
         !sameType(function1, function5));

    Type noParams1 = Type::makeFunction(
        Type(TypeKind::Void), {}
    );
    Type noParams2 = Type::makeFunction(
        Type(TypeKind::Void), {}
    );

    test("Functions without parameters",
         sameType(noParams1, noParams2));

    Type error(TypeKind::Error);

    test("Error type is compatible with integer",
         sameType(error, integer));

    test("Error type is compatible with array",
         sameType(error, array1));

    Type invalidArray(TypeKind::Array);
    Type invalidFunction(TypeKind::Function);

    test("Invalid array without element type",
         !sameType(invalidArray, array1));

    test("Invalid function without return type",
         !sameType(invalidFunction, function1));
}

void testTypeToString() {
    test("Integer representation",
         typeToString(Type(TypeKind::Integer)) == "integer");

    test("Boolean representation",
         typeToString(Type(TypeKind::Boolean)) == "boolean");

    test("Char representation",
         typeToString(Type(TypeKind::Char)) == "char");

    test("String representation",
         typeToString(Type(TypeKind::String)) == "string");

    test("Void representation",
         typeToString(Type(TypeKind::Void)) == "void");

    test("Error representation",
         typeToString(Type(TypeKind::Error)) == "<error>");

    Type integer(TypeKind::Integer);

    test("Sized array representation",
         typeToString(Type::makeArray(integer, 10))
             == "array[10] integer");

    test("Unsized array representation",
         typeToString(Type::makeArray(integer))
             == "array[] integer");

    Type nested = Type::makeArray(
        Type::makeArray(Type(TypeKind::Char), 5), 3
    );

    test("Nested array representation",
         typeToString(nested) == "array[3] array[5] char");

    Type function = Type::makeFunction(
        Type(TypeKind::Boolean),
        {Type(TypeKind::Integer), Type(TypeKind::Char)}
    );

    test("Function representation",
         typeToString(function)
             == "function boolean (integer, char)");

    Type noParams = Type::makeFunction(
        Type(TypeKind::Void), {}
    );

    test("Function without parameters representation",
         typeToString(noParams) == "function void ()");

    Type invalidArray(TypeKind::Array);
    Type invalidFunction(TypeKind::Function);

    test("Invalid array representation",
         typeToString(invalidArray) == "<invalid-array>");

    test("Invalid function representation",
         typeToString(invalidFunction) == "<invalid-function>");
}

int main() {
    testSameType();
    testTypeToString();

    std::cout << "\n-------------------------\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}
