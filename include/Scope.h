#ifndef SCOPE_H
#define SCOPE_H

#include "Symbol.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct Scope {
    int id;
    Scope* parent;

    std::unordered_map<std::string, std::shared_ptr<Symbol>> symbols;
    std::vector<std::unique_ptr<Scope>> children;

    Scope(int scopeId, Scope* parentScope = nullptr)
        : id(scopeId), parent(parentScope) {}

    Symbol* findLocal(const std::string& name) const {
        auto it = symbols.find(name);

        if (it == symbols.end()) {
            return nullptr;
        }

        return it->second.get();
    }

    Symbol* lookup(const std::string& name) const {
        const Scope* current = this;

        while (current != nullptr) {
            Symbol* symbol = current->findLocal(name);

            if (symbol != nullptr) {
                return symbol;
            }

            current = current->parent;
        }

        return nullptr;
    }
};

#endif
