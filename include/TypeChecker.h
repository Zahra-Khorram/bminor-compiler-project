#ifndef TYPE_CHECKER_H
#define TYPE_CHECKER_H

#include "AST.h"
#include "SemanticDiagnostic.h"

#include <functional>
#include <optional>
#include <vector>

class TypeChecker {
public:
    using SymbolTypeLookup = std::function<std::optional<Type>(const Node&)>;

private:
    SymbolTypeLookup symbolTypeLookup;
    std::vector<SemanticDiagnostic> diagnostics;
    std::optional<Type> currentReturnType;

    Type typeFromSpec(const Node& node) const;
    bool isValidValueType(const Type& type) const;
    Type checkExpression(Node& node);
    void checkDeclaration(Node& node);
    void checkStatement(Node& node);
    bool alwaysReturns(const Node& node) const;
    void report(const Node& node, const std::string& message);

public:
    explicit TypeChecker(SymbolTypeLookup lookup = {});

    void check(Node& program);

    const std::vector<SemanticDiagnostic>& getDiagnostics() const {
        return diagnostics;
    }

    bool hasErrors() const {
        return !diagnostics.empty();
    }
};

#endif



