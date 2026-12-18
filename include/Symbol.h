#ifndef SYMBOL_H
#define SYMBOL_H

#include "Type.h"

#include <cstddef>
#include <string>
#include <vector>

enum class SymbolKind {
    Variable,
    Function,
    Parameter
};

struct SourceLocation {
    int line;
    int column;
    std::size_t offset;

    SourceLocation(int l = 0, int c = 0, std::size_t o = 0)
        : line(l), column(c), offset(o) {}
};

struct Symbol {
    std::string name;
    SymbolKind kind;
    Type type;

    int scopeId;
    SourceLocation definitionLocation;
    std::vector<SourceLocation> references;

    bool isInitialized;
    bool isUsed;

    Symbol(
        const std::string& symbolName,
        SymbolKind symbolKind,
        const Type& symbolType,
        int scope,
        SourceLocation location
    )
        : name(symbolName),
          kind(symbolKind),
          type(symbolType),
          scopeId(scope),
          definitionLocation(location),
          isInitialized(false),
          isUsed(false) {}
};

#endif
