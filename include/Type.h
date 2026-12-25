#ifndef TYPE_H
#define TYPE_H

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class TypeKind {
    Integer,
    Boolean,
    Char,
    String,
    Void,
    Array,
    Function,
    Error
};

struct Type {
    TypeKind kind;

    // Array information
    std::shared_ptr<const Type> elementType;
    std::optional<std::size_t> arraySize;

    // Function information
    std::shared_ptr<const Type> returnType;
    std::vector<Type> parameterTypes;

    explicit Type(TypeKind k) : kind(k) {}

    static Type makeArray(
        const Type& element,
        std::optional<std::size_t> size = std::nullopt
    ) {
        Type type(TypeKind::Array);
        type.elementType = std::make_shared<const Type>(element);
        type.arraySize = size;
        return type;
    }

    static Type makeFunction(
        const Type& result,
        const std::vector<Type>& parameters
    ) {
        Type type(TypeKind::Function);
        type.returnType = std::make_shared<const Type>(result);
        type.parameterTypes = parameters;
        return type;
    }
};

// Structural type comparison
bool sameType(const Type& left, const Type& right);

// Human-readable representation, e.g. integer, array[10] integer
std::string typeToString(const Type& type);

#endif