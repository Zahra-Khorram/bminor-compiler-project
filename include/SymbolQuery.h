#ifndef SYMBOL_QUERY_H
#define SYMBOL_QUERY_H

#include "NameResolver.h"
#include "token.h"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include <vector>

// Flat, display-ready description of a symbol (for hover, tooltips, ...).
struct SymbolInfo {
    std::string name;
    std::string kind;            // "variable" | "function" | "parameter"
    std::string type;            // e.g. "integer", "(integer) -> integer"
    std::string signature;      // functions: name(parameter: type, ...) -> result
    std::string scopeKind;       // "global" | "function" | "block"
    std::string scopeName;       // function name for function scopes
    SourceLocation declaredAt;
    bool hasBody = false;        // functions: a definition exists
    SourceLocation definedAt;    // functions: location of the definition
    bool isUsed = false;
    bool isInitialized = false;
    std::size_t referenceCount = 0;
};

// Position-based questions an IDE asks the symbol table. Lines and columns are
// 1-based, exactly like the Lexer's token positions. A caret at (line, column)
// sits BEFORE the character at that column, so "res|" typed at column 5 means
// column 8.
//
// Needs the source text and the full token stream (comments included, the same
// vector the Highlighter uses) so that scope ranges can be found even while
// the code is still incomplete (e.g. a missing closing brace).
class SymbolQuery {
private:
    struct ScopeRange {
        const Scope* scope;
        std::size_t start;   // offset of '{'
        std::size_t end;     // offset of the matching '}' (or end of file)
    };

    const NameResolver& resolver;
    std::string source;
    std::vector<std::size_t> lineStarts;
    std::vector<std::size_t> semicolons;
    std::vector<ScopeRange> ranges;
    mutable std::unordered_map<const Symbol*, std::size_t> visibleFromCache;

    std::size_t visibleFrom(const Symbol& symbol) const;
    bool isVisibleAt(const Symbol& symbol, std::size_t offset) const;
    const Scope* scopeAtOffset(std::size_t offset) const;
    std::vector<const Symbol*> visibleAtOffset(std::size_t offset) const;

public:
    SymbolQuery(const NameResolver& nameResolver,
                const std::string& sourceText,
                const std::vector<Token>& tokens);

    std::size_t offsetOf(int line, int column) const;

    // Innermost scope containing the caret (the global scope if none).
    const Scope* scopeAt(int line, int column) const;

    // Every symbol usable at the caret, innermost scope first, in declaration
    // order inside a scope. Respects shadowing, scope ends and declaration
    // order ("declared later" or "inside its own initializer" => not visible).
    std::vector<const Symbol*> visibleSymbols(int line, int column) const;

    // visibleSymbols() filtered by a case-insensitive prefix.
    std::vector<const Symbol*> complete(int line, int column,
                                        const std::string& prefix) const;

    // The symbol whose name (declaration or use) the caret touches, or nullptr.
    const Symbol* symbolAt(int line, int column) const;

    SymbolInfo describe(const Symbol& symbol) const;
    static std::string format(const SymbolInfo& info);

    // Multi-line hover text, or "" when no symbol is under the caret.
    std::string hover(int line, int column) const;
};

// Hierarchical dump of the whole table (used by `bminor --symbols`).
void printSymbolTable(const SymbolTable& table, std::ostream& os);

#endif
