#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include "Scope.h"

#include <memory>
#include <string>

class SymbolTable {
private:
    std::unique_ptr<Scope> globalScope;
    Scope* currentScope;
    int nextScopeId;

public:
    SymbolTable()
        : globalScope(std::make_unique<Scope>(0)),
          currentScope(globalScope.get()),
          nextScopeId(1) {}

    Scope* getCurrentScope() const {
        return currentScope;
    }

    Scope* getGlobalScope() const {
        return globalScope.get();
    }

    Scope* enterScope() {
        auto newScope = std::make_unique<Scope>(
            nextScopeId++,
            currentScope
        );

        Scope* scopePtr = newScope.get();
        currentScope->children.push_back(std::move(newScope));
        currentScope = scopePtr;

        return currentScope;
    }

    bool exitScope() {
        if (currentScope == globalScope.get()) {
            return false;
        }

        currentScope = currentScope->parent;
        return true;
    }

    bool declareSymbol(const std::shared_ptr<Symbol>& symbol) {
        if (!symbol || currentScope == nullptr) {
            return false;
        }

        if (currentScope->findLocal(symbol->name) != nullptr) {
            return false;
        }

        symbol->scopeId = currentScope->id;
        currentScope->symbols[symbol->name] = symbol;

        return true;
    }

    Symbol* lookup(const std::string& name) const {
        if (currentScope == nullptr) {
            return nullptr;
        }

        return currentScope->lookup(name);
    }

    Symbol* lookupLocal(const std::string& name) const {
        if (currentScope == nullptr) {
            return nullptr;
        }

        return currentScope->findLocal(name);
    }
};

#endif
