#ifndef TYPE_UTILS_H
#define TYPE_UTILS_H

// Helpers that work on the shared Type (Type.h is intentionally untouched).
// Everything lives in namespace typeutil, so it cannot clash with helpers a
// teammate adds elsewhere.

#include "Type.h"

#include <cstddef>
#include <string>

namespace typeutil {

inline bool containsError(const Type& type) {
    if (type.kind == TypeKind::Error) return true;

    if (type.kind == TypeKind::Array) {
        return type.elementType && containsError(*type.elementType);
    }

    if (type.kind == TypeKind::Function) {
        if (type.returnType && containsError(*type.returnType)) return true;
        for (const Type& parameter : type.parameterTypes) {
            if (containsError(parameter)) return true;
        }
    }
    return false;
}

// Structural equality. Array SIZES are deliberately ignored: "array [3] integer"
// and "array [] integer" are the same type for prototype/definition matching.
inline bool typesEqual(const Type& a, const Type& b) {
    if (a.kind != b.kind) return false;

    if (a.kind == TypeKind::Array) {
        if (!a.elementType || !b.elementType) return !a.elementType && !b.elementType;
        return typesEqual(*a.elementType, *b.elementType);
    }

    if (a.kind == TypeKind::Function) {
        if (!a.returnType || !b.returnType) return false;
        if (a.parameterTypes.size() != b.parameterTypes.size()) return false;
        if (!typesEqual(*a.returnType, *b.returnType)) return false;

        for (std::size_t i = 0; i < a.parameterTypes.size(); i++) {
            if (!typesEqual(a.parameterTypes[i], b.parameterTypes[i])) return false;
        }
    }
    return true;
}

inline std::string typeToString(const Type& type) {
    switch (type.kind) {
        case TypeKind::Integer: return "integer";
        case TypeKind::Boolean: return "boolean";
        case TypeKind::Char:    return "char";
        case TypeKind::String:  return "string";
        case TypeKind::Void:    return "void";
        case TypeKind::Error:   return "<error>";

        case TypeKind::Array: {
            std::string size =
                type.arraySize ? std::to_string(*type.arraySize) : "";
            std::string element =
                type.elementType ? typeutil::typeToString(*type.elementType) : "<error>";
            return "array [" + size + "] " + element;
        }

        case TypeKind::Function: {
            std::string out = "(";
            for (std::size_t i = 0; i < type.parameterTypes.size(); i++) {
                if (i > 0) out += ", ";
                out += typeutil::typeToString(type.parameterTypes[i]);
            }
            out += ") -> ";
            out += type.returnType ? typeutil::typeToString(*type.returnType) : "<error>";
            return out;
        }
    }
    return "<error>";
}

} // namespace typeutil

#endif

