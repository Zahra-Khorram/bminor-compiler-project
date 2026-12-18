
#include "NameResolver.h"

#include <sstream>

SourceLocation NameResolver::getLocation(const Node& node) const {
    return SourceLocation(
        node.line,
        node.column,
        node.offset
    );
}

void NameResolver::addError(
    const Node& node,
    const std::string& message
) {
    std::ostringstream out;

    out << node.line << ":" << node.column
        << ": semantic error: " << message;

    errors.push_back(out.str());
}

void NameResolver::addWarning(
    const Node& node,
    const std::string& message
) {
    std::ostringstream out;

    out << node.line << ":" << node.column
        << ": warning: " << message;

    warnings.push_back(out.str());
}

Type NameResolver::buildType(const Node& typeNode) const {
    if (typeNode.kind != NodeKind::TypeSpec) {
        return Type(TypeKind::Error);
    }

    if (typeNode.text == "integer") {
        return Type(TypeKind::Integer);
    }

    if (typeNode.text == "boolean") {
        return Type(TypeKind::Boolean);
    }

    if (typeNode.text == "char") {
        return Type(TypeKind::Char);
    }

    if (typeNode.text == "string") {
        return Type(TypeKind::String);
    }

    if (typeNode.text == "void") {
        return Type(TypeKind::Void);
    }

    if (typeNode.text == "array") {
        if (typeNode.children.empty() || !typeNode.children[0]) {
            return Type(TypeKind::Error);
        }

        Type elementType = buildType(*typeNode.children[0]);

        return Type::makeArray(elementType);
    }

    if (typeNode.text == "function") {
        if (typeNode.children.empty() || !typeNode.children[0]) {
            return Type(TypeKind::Error);
        }

        Type returnType = buildType(*typeNode.children[0]);
        std::vector<Type> parameterTypes;

        for (std::size_t i = 1; i < typeNode.children.size(); i++) {
            const Node& parameter = *typeNode.children[i];

            if (parameter.kind == NodeKind::Param &&
                !parameter.children.empty()) {
                parameterTypes.push_back(
                    buildType(*parameter.children[0])
                );
            }
        }

        return Type::makeFunction(returnType, parameterTypes);
    }

    return Type(TypeKind::Error);
}

