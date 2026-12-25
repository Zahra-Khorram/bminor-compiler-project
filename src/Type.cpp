
#include "Type.h"

#include <sstream>

bool sameType(const Type& left, const Type& right) {
    // Error types are compatible with all types
    // to prevent cascading type errors.
    if (left.kind == TypeKind::Error ||
        right.kind == TypeKind::Error) {
        return true;
    }

    if (left.kind != right.kind) {
        return false;
    }

    switch (left.kind) {
        case TypeKind::Integer:
        case TypeKind::Boolean:
        case TypeKind::Char:
        case TypeKind::String:
        case TypeKind::Void:
            return true;

        case TypeKind::Array:
            if (!left.elementType || !right.elementType) {
                return false;
            }

            // Array sizes are not considered in type equality.
            return sameType(
                *left.elementType,
                *right.elementType
            );

        case TypeKind::Function:
            if (!left.returnType || !right.returnType) {
                return false;
            }

            if (!sameType(
                    *left.returnType,
                    *right.returnType)) {
                return false;
            }

            if (left.parameterTypes.size() !=
                right.parameterTypes.size()) {
                return false;
            }

            for (std::size_t i = 0;
                 i < left.parameterTypes.size(); ++i) {
                if (!sameType(
                        left.parameterTypes[i],
                        right.parameterTypes[i])) {
                    return false;
                }
            }

            return true;

        case TypeKind::Error:
            return true;
    }

    return false;
}

std::string typeToString(const Type& type) {
    switch (type.kind) {
        case TypeKind::Integer:
            return "integer";

        case TypeKind::Boolean:
            return "boolean";

        case TypeKind::Char:
            return "char";

        case TypeKind::String:
            return "string";

        case TypeKind::Void:
            return "void";

        case TypeKind::Error:
            return "<error>";

        case TypeKind::Array: {
            if (!type.elementType) {
                return "<invalid-array>";
            }

            std::string size = type.arraySize
                ? std::to_string(*type.arraySize)
                : "";

            return "array[" + size + "] " +
                   typeToString(*type.elementType);
        }

        case TypeKind::Function: {
            if (!type.returnType) {
                return "<invalid-function>";
            }

            std::ostringstream result;

            result << "function "
                   << typeToString(*type.returnType)
                   << " (";

            for (std::size_t i = 0;
                 i < type.parameterTypes.size(); ++i) {
                if (i > 0) {
                    result << ", ";
                }

                result << typeToString(
                    type.parameterTypes[i]
                );
            }

            result << ")";

            return result.str();
        }
    }

    return "<unknown>";
}
