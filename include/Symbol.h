#ifndef SYMBOL_H
#define SYMBOL_H

#include "Type.h"

#include <cstddef>
#include <string>
#include <vector>

struct Scope;

enum class SymbolKind {
    Variable,
    Function,
    Parameter
};

inline const char* symbolKindName(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::Variable:  return "variable";
        case SymbolKind::Function:  return "function";
        case SymbolKind::Parameter: return "parameter";
    }
    return "?";
}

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
    Type type;                 // for functions: the function type (signature)

    int scopeId;
    Scope* scope;              // enclosing scope; set by SymbolTable::declareSymbol

    // Site of the FIRST declaration (for a function with a prototype this is
    // the prototype, otherwise the definition).
    SourceLocation definitionLocation;
    // Functions only: site of the definition (the declaration with a body).
    SourceLocation bodyLocation;
    // Every use of the symbol (the declaration itself is not included).
    std::vector<SourceLocation> references;

    bool isInitialized;        // assigned (or given an initializer) before use
    bool isUsed;               // read somewhere
    bool isDefined;            // functions: a body has been seen

    Symbol(
        const std::string& symbolName,
        SymbolKind symbolKind,
        const Type& symbolType,
        int scopeIdentifier,
        SourceLocation location
    )
        : name(symbolName),
          kind(symbolKind),
          type(symbolType),
          scopeId(scopeIdentifier),
          scope(nullptr),
          definitionLocation(location),
          bodyLocation(),
          references(),
          isInitialized(false),
          isUsed(false),
          isDefined(false) {}
};

#endif
