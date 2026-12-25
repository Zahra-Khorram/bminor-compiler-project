#ifndef NAME_RESOLVER_H
#define NAME_RESOLVER_H

#include "AST.h"
#include "SemanticDiagnostic.h"
#include "SymbolTable.h"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct ResolverOptions {
    // true  (default): a function may be called before its declaration/definition
    //                  appears in the file (names are collected in pass 1).
    // false           : a function must be declared (prototype or definition)
    //                  textually before its first use.
    // Global VARIABLES must always be declared before use, in both modes.
    bool allowForwardFunctionReference = true;
};

// Builds the hierarchical symbol table and resolves every identifier of the AST
// to its declaration (two passes, see docs/SEMANTICS.md).
//
// The AST is only READ. Results are published through side tables, so the
// shared AST/Type classes need no changes and the type checker can reuse them:
//     resolver.symbolFor(identifierNode)   -> the Symbol an identifier refers to
//     resolver.symbolFor(declarationNode)  -> the Symbol a VarDecl/FuncDecl/Param declares
//     resolver.scopeFor(blockNode)         -> the Scope created for a Block
class NameResolver {
private:
    SymbolTable symbolTable;
    ResolverOptions options;
    std::string currentFile;

    std::vector<SemanticDiagnostic> diagnostics;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::vector<std::string> infos;

    std::unordered_map<const Node*, Symbol*> bindings;
    std::unordered_map<const Node*, Scope*> scopeNodes;
    std::unordered_map<const Symbol*, const Node*> declarationNodes;
    std::unordered_set<const Symbol*> warnedUninitialized;
    const Symbol* currentGlobalInitializer;

    // pass 1
    void declarationScan(const Node& program);
    void declareGlobalVariable(const Node& declaration);
    void declareGlobalFunction(const Node& declaration);
    void checkDuplicateParameters(const Node& function);
    void reportRedeclaration(const Node& node, const Symbol& previous);

    // pass 2
    void resolveProgram(const Node& program);
    void resolveGlobalVariable(const Node& declaration);
    void resolveGlobalFunction(const Node& declaration);
    void resolveFunction(const Node& function);
    void resolveBlock(const Node& block);
    void resolveNode(const Node& node);
    void resolveLocalVariable(const Node& declaration);
    void resolveIdentifier(const Node& node, bool isWrite);
    void resolveTypeExpressions(const Node& typeNode);

    void warnIfShadowing(const Node& node, const std::string& what);
    void exitScopeChecked();
    void reportUndefinedPrototypes();
    void finalizeDiagnostics();

    Type buildType(const Node& typeNode) const;
    Type buildFunctionType(const Node& function) const;

    SourceLocation getLocation(const Node& node) const;

    void report(DiagnosticSeverity severity,
                const SourceLocation& location,
                std::size_t length,
                const std::string& message);
    void reportAt(DiagnosticSeverity severity,
                  const Node& node,
                  const std::string& message);

public:
    // Default constructor kept exactly as before (so existing code such as
    // `NameResolver resolver;` or `NameResolver resolver = {};` still compiles).
    NameResolver() : currentGlobalInitializer(nullptr) {}

    explicit NameResolver(ResolverOptions resolverOptions)
        : options(resolverOptions), currentGlobalInitializer(nullptr) {}

    // May be called repeatedly; every call starts from a clean state.
    void resolve(const Node& program, const std::string& fileName = "");

    const std::vector<std::string>& getErrors() const { return errors; }
    const std::vector<std::string>& getWarnings() const { return warnings; }
    const std::vector<std::string>& getInfos() const { return infos; }
    const std::vector<SemanticDiagnostic>& getDiagnostics() const { return diagnostics; }
    bool hasErrors() const { return !errors.empty(); }

    const SymbolTable& getSymbolTable() const { return symbolTable; }
    const ResolverOptions& getOptions() const { return options; }

    Symbol* symbolFor(const Node& node) const;
    Scope* scopeFor(const Node& node) const;
    const Node* declarationNode(const Symbol* symbol) const;

    const std::unordered_map<const Node*, Symbol*>& getBindings() const { return bindings; }
    const std::unordered_map<const Node*, Scope*>& getScopeNodes() const { return scopeNodes; }
};

#endif
