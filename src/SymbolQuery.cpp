#include "SymbolQuery.h"
#include "TypeUtils.h"

#include <algorithm>
#include <cctype>
#include <ostream>
#include <unordered_set>

using namespace std;

namespace {

const size_t never = string::npos;

size_t maxOffsetIn(const Node& node) {
    size_t result = node.offset;
    for (const auto& child : node.children) {
        if (child) result = max(result, maxOffsetIn(*child));
    }
    return result;
}

bool startsWithIgnoreCase(const string& text, const string& prefix) {
    if (prefix.size() > text.size()) return false;

    for (size_t i = 0; i < prefix.size(); i++) {
        if (tolower(static_cast<unsigned char>(text[i])) !=
            tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

string locText(const SourceLocation& location) {
    return to_string(location.line) + ":" + to_string(location.column);
}

} // namespace

SymbolQuery::SymbolQuery(const NameResolver& nameResolver,
                         const string& sourceText,
                         const vector<Token>& tokens)
    : resolver(nameResolver), source(sourceText) {

    lineStarts.push_back(0);
    for (size_t i = 0; i < source.size(); i++) {
        if (source[i] == '\n') lineStarts.push_back(i + 1);
    }

    // Brace matching and statement terminators straight from the tokens
    // (strings and comments are single tokens, so braces inside them are safe).
    unordered_map<size_t, size_t> closeOf;
    vector<size_t> open;

    for (const Token& token : tokens) {
        if (token.type != TokenType::Delimiter) continue;

        if (token.lexeme == "{") {
            open.push_back(token.offset);
        } else if (token.lexeme == "}" && !open.empty()) {
            closeOf[open.back()] = token.offset;
            open.pop_back();
        } else if (token.lexeme == ";") {
            semicolons.push_back(token.offset);
        }
    }

    for (const auto& entry : resolver.getScopeNodes()) {
        const size_t start = entry.first->offset;
        auto it = closeOf.find(start);
        const size_t end = (it != closeOf.end()) ? it->second : source.size();
        ranges.push_back({entry.second, start, end});
    }
}

size_t SymbolQuery::offsetOf(int line, int column) const {
    if (line < 1) return 0;
    if (static_cast<size_t>(line) > lineStarts.size()) return source.size();

    const size_t index = static_cast<size_t>(line) - 1;
    const size_t start = lineStarts[index];
    size_t lineEnd = (index + 1 < lineStarts.size()) ? lineStarts[index + 1] - 1
                                                     : source.size();
    const size_t wanted = start + (column > 1 ? static_cast<size_t>(column) - 1 : 0);
    return min(wanted, lineEnd);
}

const Scope* SymbolQuery::scopeAtOffset(size_t offset) const {
    const Scope* best = resolver.getSymbolTable().getGlobalScope();
    size_t bestSize = never;
    bool found = false;

    for (const ScopeRange& range : ranges) {
        if (offset > range.start && offset <= range.end) {
            const size_t size = range.end - range.start;
            if (!found || size < bestSize) {
                best = range.scope;
                bestSize = size;
                found = true;
            }
        }
    }
    return best;
}

const Scope* SymbolQuery::scopeAt(int line, int column) const {
    return scopeAtOffset(offsetOf(line, column));
}

// A variable becomes visible right after the ';' that ends its declaration
// (so it is NOT visible inside its own initializer).
size_t SymbolQuery::visibleFrom(const Symbol& symbol) const {
    auto cached = visibleFromCache.find(&symbol);
    if (cached != visibleFromCache.end()) return cached->second;

    size_t result = symbol.definitionLocation.offset;

    const Node* declaration = resolver.declarationNode(&symbol);
    if (symbol.kind == SymbolKind::Variable && declaration != nullptr) {
        const size_t last = maxOffsetIn(*declaration);
        auto terminator = upper_bound(semicolons.begin(), semicolons.end(), last);
        result = (terminator != semicolons.end()) ? *terminator + 1 : never;
    }

    visibleFromCache[&symbol] = result;
    return result;
}

bool SymbolQuery::isVisibleAt(const Symbol& symbol, size_t offset) const {
    switch (symbol.kind) {
        case SymbolKind::Parameter:
            return true;    // the scope range already limits it to the body
        case SymbolKind::Function:
            return resolver.getOptions().allowForwardFunctionReference ||
                   offset >= symbol.definitionLocation.offset;
        case SymbolKind::Variable:
            return offset >= visibleFrom(symbol);
    }
    return false;
}

vector<const Symbol*> SymbolQuery::visibleAtOffset(size_t offset) const {
    vector<const Symbol*> result;
    unordered_set<string> seen;

    for (const Scope* scope = scopeAtOffset(offset); scope != nullptr;
         scope = scope->parent) {
        for (const Symbol* symbol : scope->orderedSymbols) {
            if (seen.count(symbol->name)) continue;       // hidden by an inner symbol
            if (!isVisibleAt(*symbol, offset)) continue;  // not declared yet: must not hide outer ones

            seen.insert(symbol->name);
            result.push_back(symbol);
        }
    }
    return result;
}

vector<const Symbol*> SymbolQuery::visibleSymbols(int line, int column) const {
    return visibleAtOffset(offsetOf(line, column));
}

vector<const Symbol*> SymbolQuery::complete(int line, int column,
                                            const string& prefix) const {
    vector<const Symbol*> result;
    for (const Symbol* symbol : visibleSymbols(line, column)) {
        if (startsWithIgnoreCase(symbol->name, prefix)) result.push_back(symbol);
    }
    return result;
}

const Symbol* SymbolQuery::symbolAt(int line, int column) const {
    const size_t caret = offsetOf(line, column);

    const Symbol* best = nullptr;
    size_t bestStart = 0;

    // Only identifier-like nodes are ever bound (Identifier, VarDecl,
    // FuncDecl, Param); each starts exactly at its name.
    for (const auto& entry : resolver.getBindings()) {
        const Node& node = *entry.first;
        if (caret >= node.offset && caret < node.offset + node.text.size()) {
            if (best == nullptr || node.offset > bestStart) {
                best = entry.second;
                bestStart = node.offset;
            }
        }
    }
    return best;
}

SymbolInfo SymbolQuery::describe(const Symbol& symbol) const {
    SymbolInfo info;
    info.name = symbol.name;
    info.kind = symbolKindName(symbol.kind);
    info.type = typeutil::typeToString(symbol.type);
    if (symbol.kind == SymbolKind::Function) {
        const Node* declaration = resolver.declarationNode(&symbol);
        std::string signature = symbol.name + "(";
        std::size_t parameterIndex = 0;
        if (declaration != nullptr) {
            for (const auto& child : declaration->children) {
                if (!child || child->kind != NodeKind::Param) continue;
                if (parameterIndex > 0) signature += ", ";
                signature += child->text + ": ";
                if (parameterIndex < symbol.type.parameterTypes.size()) {
                    signature += typeutil::typeToString(
                        symbol.type.parameterTypes[parameterIndex]);
                } else {
                    signature += "<unknown>";
                }
                ++parameterIndex;
            }
        }
        // If a malformed/prototype node has no parameter nodes, keep the
        // function type itself as an informative fallback.
        if (parameterIndex == 0 && !symbol.type.parameterTypes.empty()) {
            for (std::size_t i = 0; i < symbol.type.parameterTypes.size(); ++i) {
                if (i > 0) signature += ", ";
                signature += typeutil::typeToString(symbol.type.parameterTypes[i]);
            }
        }
        signature += ") -> ";
        signature += symbol.type.returnType
            ? typeutil::typeToString(*symbol.type.returnType)
            : "<unknown>";
        info.signature = signature;
    }
    info.declaredAt = symbol.definitionLocation;
    info.hasBody = symbol.isDefined;
    info.definedAt = symbol.bodyLocation;
    info.isUsed = symbol.isUsed;
    info.isInitialized = symbol.isInitialized;
    info.referenceCount = symbol.references.size();

    if (symbol.scope != nullptr) {
        info.scopeKind = scopeKindName(symbol.scope->kind);
        info.scopeName = symbol.scope->name;
    }
    return info;
}

string SymbolQuery::format(const SymbolInfo& info) {
    string out = info.kind + " '" + info.name + "': " + info.type + "\n";

    if (info.kind == "function" && !info.signature.empty()) {
        out += "  signature: " + info.signature + "\n";
    }

    out += "  declared at " + locText(info.declaredAt) + " (" + info.scopeKind +
           " scope";
    if (!info.scopeName.empty()) out += " '" + info.scopeName + "'";
    out += ")\n";

    if (info.kind == "function") {
        out += info.hasBody ? "  defined at " + locText(info.definedAt) + "\n"
                            : "  prototype only (no definition)\n";
    }

    out += "  references: " + to_string(info.referenceCount) + "\n";
    return out;
}

string SymbolQuery::hover(int line, int column) const {
    const Symbol* symbol = symbolAt(line, column);
    if (symbol == nullptr) return "";
    return format(describe(*symbol));
}

// ------------------------------------------------------------ table dump

namespace {

void printScope(const Scope& scope, ostream& os, int depth) {
    const string indent(static_cast<size_t>(depth) * 2, ' ');

    switch (scope.kind) {
        case ScopeKind::Global:
            os << indent << "Global Scope\n";
            break;
        case ScopeKind::Function:
            os << indent << "Function Scope [" << scope.name << "]\n";
            break;
        case ScopeKind::Block:
            os << indent << "Block Scope\n";
            break;
    }

    const string inner = indent + "  ";
    for (const Symbol* symbol : scope.orderedSymbols) {
        os << inner << "[" << symbolKindName(symbol->kind) << "] '" << symbol->name
           << "' : " << typeutil::typeToString(symbol->type)
           << "  defined at " << locText(symbol->definitionLocation);

        if (symbol->kind == SymbolKind::Function) {
            os << (symbol->isDefined
                       ? " (body at " + locText(symbol->bodyLocation) + ")"
                       : " (prototype only)");
        }
        os << "\n";
    }

    for (const auto& child : scope.children) {
        printScope(*child, os, depth + 1);
    }
}

} // namespace

void printSymbolTable(const SymbolTable& table, ostream& os) {
    printScope(*table.getGlobalScope(), os, 0);
}
