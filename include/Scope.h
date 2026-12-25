#ifndef SCOPE_H
#define SCOPE_H

#include "Symbol.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

enum class ScopeKind {
    Global,
    Function,   // parameters + the outermost declarations of a function body
    Block       // any nested { ... }
};

inline const char* scopeKindName(ScopeKind kind) {
    switch (kind) {
        case ScopeKind::Global:   return "global";
        case ScopeKind::Function: return "function";
        case ScopeKind::Block:    return "block";
    }
    return "?";
}

struct Scope {
    int id;
    Scope* parent;
    ScopeKind kind;
    std::string name;          // function name for Function scopes, otherwise empty

    std::unordered_map<std::string, std::shared_ptr<Symbol>> symbols;
    // The same symbols in declaration order (the map above is unordered).
    std::vector<Symbol*> orderedSymbols;
    std::vector<std::unique_ptr<Scope>> children;

    Scope(int scopeId,
          Scope* parentScope = nullptr,
          ScopeKind scopeKind = ScopeKind::Block,
          const std::string& scopeName = "")
        : id(scopeId),
          parent(parentScope),
          kind(parentScope == nullptr ? ScopeKind::Global : scopeKind),
          name(scopeName) {}

    Symbol* findLocal(const std::string& symbolName) const {
        auto it = symbols.find(symbolName);

        if (it == symbols.end()) {
            return nullptr;
        }

        return it->second.get();
    }

    Symbol* lookup(const std::string& symbolName) const {
        const Scope* current = this;

        while (current != nullptr) {
            Symbol* symbol = current->findLocal(symbolName);

            if (symbol != nullptr) {
                return symbol;
            }

            current = current->parent;
        }

        return nullptr;
    }
};

#endif
