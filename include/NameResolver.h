
#ifndef NAME_RESOLVER_H
#define NAME_RESOLVER_H

#include "AST.h"
#include "SymbolTable.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class NameResolver {
private:
    SymbolTable symbolTable;

    std::vector<std::string> errors;
    std::vector<std::string> warnings;

    std::unordered_map<std::string, const Node*> functionDefinitions;

    void declarationScan(const Node& program);
    void resolveNode(const Node& node);
    void resolveFunction(const Node& function);
    void resolveBlock(const Node& block);

    Type buildType(const Node& typeNode) const;

    SourceLocation getLocation(const Node& node) const;

    void addError(const Node& node, const std::string& message);
    void addWarning(const Node& node, const std::string& message);

public:
    void resolve(const Node& program);

    const std::vector<std::string>& getErrors() const {
        return errors;
    }

    const std::vector<std::string>& getWarnings() const {
        return warnings;
    }

    const SymbolTable& getSymbolTable() const {
        return symbolTable;
    }
};

#endif

