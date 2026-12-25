#include "NameResolver.h"
#include "TypeUtils.h"

#include <algorithm>
#include <memory>
#include <optional>

using namespace std;

namespace {

string locText(const SourceLocation& location) {
    return to_string(location.line) + ":" + to_string(location.column);
}

bool hasInitializer(const Node& declaration) {
    return declaration.children.size() > 1 && declaration.children[1];
}

const Node* findBody(const Node& function) {
    for (const auto& child : function.children) {
        if (child && child->kind == NodeKind::Block) return child.get();
    }
    return nullptr;
}

// Nodes whose `text` is a name that starts exactly at node.offset.
bool isNamedNode(NodeKind kind) {
    return kind == NodeKind::Identifier || kind == NodeKind::VarDecl ||
           kind == NodeKind::FuncDecl || kind == NodeKind::Param;
}

} // namespace

// ============================================================== plumbing

SourceLocation NameResolver::getLocation(const Node& node) const {
    return SourceLocation(node.line, node.column, node.offset);
}

void NameResolver::report(DiagnosticSeverity severity,
                          const SourceLocation& location,
                          size_t length,
                          const string& message) {
    SemanticDiagnostic diagnostic;
    diagnostic.severity = severity;
    diagnostic.message = message;
    diagnostic.fileName = currentFile;
    diagnostic.line = location.line;
    diagnostic.column = location.column;
    diagnostic.length = length == 0 ? 1 : length;
    diagnostics.push_back(diagnostic);
}

void NameResolver::reportAt(DiagnosticSeverity severity,
                            const Node& node,
                            const string& message) {
    report(severity, getLocation(node),
           isNamedNode(node.kind) ? node.text.size() : 1, message);
}

Symbol* NameResolver::symbolFor(const Node& node) const {
    auto it = bindings.find(&node);
    return it == bindings.end() ? nullptr : it->second;
}

Scope* NameResolver::scopeFor(const Node& node) const {
    auto it = scopeNodes.find(&node);
    return it == scopeNodes.end() ? nullptr : it->second;
}

const Node* NameResolver::declarationNode(const Symbol* symbol) const {
    auto it = declarationNodes.find(symbol);
    return it == declarationNodes.end() ? nullptr : it->second;
}

void NameResolver::resolve(const Node& program, const string& fileName) {
    symbolTable = SymbolTable();
    currentFile = fileName;
    diagnostics.clear();
    errors.clear();
    warnings.clear();
    infos.clear();
    bindings.clear();
    scopeNodes.clear();
    declarationNodes.clear();
    warnedUninitialized.clear();
    currentGlobalInitializer = nullptr;

    declarationScan(program);          // pass 1: collect global names
    resolveProgram(program);           // pass 2: resolve every reference
    reportUndefinedPrototypes();
    finalizeDiagnostics();
}

void NameResolver::finalizeDiagnostics() {
    stable_sort(diagnostics.begin(), diagnostics.end(),
                [](const SemanticDiagnostic& a, const SemanticDiagnostic& b) {
                    if (a.line != b.line) return a.line < b.line;
                    return a.column < b.column;
                });

    for (const SemanticDiagnostic& d : diagnostics) {
        switch (d.severity) {
            case DiagnosticSeverity::Error:   errors.push_back(d.toString());   break;
            case DiagnosticSeverity::Warning: warnings.push_back(d.toString()); break;
            case DiagnosticSeverity::Info:    infos.push_back(d.toString());    break;
        }
    }
}

// ================================================================= types

Type NameResolver::buildType(const Node& typeNode) const {
    if (typeNode.kind != NodeKind::TypeSpec) return Type(TypeKind::Error);

    const string& name = typeNode.text;

    if (name == "integer") return Type(TypeKind::Integer);
    if (name == "boolean") return Type(TypeKind::Boolean);
    if (name == "char")    return Type(TypeKind::Char);
    if (name == "string")  return Type(TypeKind::String);
    if (name == "void")    return Type(TypeKind::Void);

    if (name == "array") {
        if (typeNode.children.empty() || !typeNode.children[0]) {
            return Type(TypeKind::Error);
        }

        optional<size_t> size;
        if (typeNode.children.size() > 1 && typeNode.children[1] &&
            typeNode.children[1]->kind == NodeKind::IntLiteral) {
            try {
                size = static_cast<size_t>(stoull(typeNode.children[1]->text));
            } catch (...) {
                size = nullopt;     // out of range: leave the size unknown
            }
        }
        return Type::makeArray(buildType(*typeNode.children[0]), size);
    }

    if (name == "function") {
        return buildFunctionType(typeNode);
    }

    return Type(TypeKind::Error);
}

// Works for both a FuncDecl and a function TypeSpec: children are
// [return TypeSpec, Param..., Block?].
Type NameResolver::buildFunctionType(const Node& function) const {
    Type result(TypeKind::Error);
    vector<Type> parameters;

    if (!function.children.empty() && function.children[0]) {
        result = buildType(*function.children[0]);
    }

    for (size_t i = 1; i < function.children.size(); i++) {
        const auto& child = function.children[i];
        if (!child || child->kind != NodeKind::Param) continue;

        if (!child->children.empty() && child->children[0]) {
            parameters.push_back(buildType(*child->children[0]));
        } else {
            parameters.push_back(Type(TypeKind::Error));
        }
    }
    return Type::makeFunction(result, parameters);
}

// Array sizes are expressions and may mention names: "array [N] integer".
void NameResolver::resolveTypeExpressions(const Node& typeNode) {
    if (typeNode.kind != NodeKind::TypeSpec) return;

    if (typeNode.text == "array") {
        if (!typeNode.children.empty() && typeNode.children[0]) {
            resolveTypeExpressions(*typeNode.children[0]);
        }
        if (typeNode.children.size() > 1 && typeNode.children[1]) {
            resolveNode(*typeNode.children[1]);
        }
    }
    else if (typeNode.text == "function") {
        for (const auto& child : typeNode.children) {
            if (!child) continue;
            if (child->kind == NodeKind::TypeSpec) {
                resolveTypeExpressions(*child);
            } else if (child->kind == NodeKind::Param &&
                       !child->children.empty() && child->children[0]) {
                resolveTypeExpressions(*child->children[0]);
            }
        }
    }
}

// ============================================================ pass 1

void NameResolver::declarationScan(const Node& program) {
    for (const auto& child : program.children) {
        if (!child) continue;

        if (child->kind == NodeKind::VarDecl)       declareGlobalVariable(*child);
        else if (child->kind == NodeKind::FuncDecl) declareGlobalFunction(*child);
    }
}

void NameResolver::reportRedeclaration(const Node& node, const Symbol& previous) {
    const bool sameKind =
        (previous.kind == SymbolKind::Function) == (node.kind == NodeKind::FuncDecl);

    string message;
    if (sameKind) {
        message = "redeclaration of '" + node.text + "'";
    } else {
        message = "'" + node.text + "' redeclared as a different kind of symbol";
    }
    message += " (previous declaration at " + locText(previous.definitionLocation) + ")";

    reportAt(DiagnosticSeverity::Error, node, message);
}

void NameResolver::declareGlobalVariable(const Node& declaration) {
    if (declaration.children.empty() || !declaration.children[0]) return;

    auto symbol = make_shared<Symbol>(
        declaration.text,
        SymbolKind::Variable,
        buildType(*declaration.children[0]),
        0,
        getLocation(declaration));

    // Globals are zero-initialised by the language, so they never trigger
    // "used before initialization".
    symbol->isInitialized = true;

    if (symbolTable.declareSymbol(symbol)) {
        bindings[&declaration] = symbol.get();
        declarationNodes[symbol.get()] = &declaration;
        return;
    }

    const Symbol* previous = symbolTable.lookupLocal(declaration.text);
    if (previous != nullptr) reportRedeclaration(declaration, *previous);
}

void NameResolver::checkDuplicateParameters(const Node& function) {
    vector<const Node*> seen;

    for (const auto& child : function.children) {
        if (!child || child->kind != NodeKind::Param) continue;

        for (const Node* earlier : seen) {
            if (earlier->text == child->text) {
                reportAt(DiagnosticSeverity::Error, *child,
                         "duplicate parameter '" + child->text +
                         "' (previous declaration at " +
                         locText(getLocation(*earlier)) + ")");
                break;
            }
        }
        seen.push_back(child.get());
    }
}

void NameResolver::declareGlobalFunction(const Node& declaration) {
    if (declaration.children.empty() || !declaration.children[0]) return;

    checkDuplicateParameters(declaration);

    const Type signature = buildFunctionType(declaration);
    const bool hasBody = findBody(declaration) != nullptr;
    Symbol* existing = symbolTable.lookupLocal(declaration.text);

    if (existing == nullptr) {
        auto symbol = make_shared<Symbol>(
            declaration.text,
            SymbolKind::Function,
            signature,
            0,
            getLocation(declaration));

        symbol->isInitialized = true;
        symbol->isDefined = hasBody;
        if (hasBody) symbol->bodyLocation = getLocation(declaration);

        symbolTable.declareSymbol(symbol);
        bindings[&declaration] = symbol.get();
        declarationNodes[symbol.get()] = &declaration;
        return;
    }

    if (existing->kind != SymbolKind::Function) {
        reportRedeclaration(declaration, *existing);
        return;
    }

    // Prototype / definition consistency (skipped if a type is already broken,
    // to avoid cascading errors).
    if (!typeutil::containsError(existing->type) &&
        !typeutil::containsError(signature) &&
        !typeutil::typesEqual(existing->type, signature)) {
        reportAt(DiagnosticSeverity::Error, declaration,
                 "conflicting declaration of function '" + declaration.text +
                 "': " + typeutil::typeToString(signature) +
                 " does not match previous declaration " +
                 typeutil::typeToString(existing->type) + " at " +
                 locText(existing->definitionLocation));
        return;
    }

    bindings[&declaration] = existing;

    if (hasBody) {
        if (existing->isDefined) {
            reportAt(DiagnosticSeverity::Error, declaration,
                     "redefinition of function '" + declaration.text +
                     "' (previously defined at " +
                     locText(existing->bodyLocation) + ")");
        } else {
            existing->isDefined = true;
            existing->bodyLocation = getLocation(declaration);
        }
    }
}

// ============================================================ pass 2

void NameResolver::resolveProgram(const Node& program) {
    for (const auto& child : program.children) {
        if (!child) continue;

        if (child->kind == NodeKind::VarDecl)       resolveGlobalVariable(*child);
        else if (child->kind == NodeKind::FuncDecl) resolveGlobalFunction(*child);
    }
}

void NameResolver::resolveGlobalVariable(const Node& declaration) {
    if (!declaration.children.empty() && declaration.children[0]) {
        resolveTypeExpressions(*declaration.children[0]);
    }

    if (hasInitializer(declaration)) {
        const Symbol* previous = currentGlobalInitializer;
        currentGlobalInitializer = symbolFor(declaration);
        resolveNode(*declaration.children[1]);
        currentGlobalInitializer = previous;
    }
}

void NameResolver::resolveGlobalFunction(const Node& declaration) {
    for (const auto& child : declaration.children) {
        if (!child) continue;

        if (child->kind == NodeKind::TypeSpec) {
            resolveTypeExpressions(*child);
        } else if (child->kind == NodeKind::Param &&
                   !child->children.empty() && child->children[0]) {
            resolveTypeExpressions(*child->children[0]);
        }
    }

    if (findBody(declaration) != nullptr) resolveFunction(declaration);
}

void NameResolver::warnIfShadowing(const Node& node, const string& what) {
    Scope* current = symbolTable.getCurrentScope();

    if (current == nullptr || current->parent == nullptr) return;
    if (current->findLocal(node.text) != nullptr) return;     // that is a redeclaration

    const Symbol* outer = current->parent->lookup(node.text);
    if (outer == nullptr) return;

    // A global declared further down the file is not visible here yet.
    if (outer->scope == symbolTable.getGlobalScope() &&
        outer->definitionLocation.offset > node.offset &&
        (outer->kind == SymbolKind::Variable ||
         !options.allowForwardFunctionReference)) {
        return;
    }

    reportAt(DiagnosticSeverity::Warning, node,
             what + " '" + node.text + "' shadows a " +
             symbolKindName(outer->kind) + " declared in an outer scope (at " +
             locText(outer->definitionLocation) + ")");
}

void NameResolver::exitScopeChecked() {
    Scope* scope = symbolTable.getCurrentScope();

    for (const Symbol* symbol : scope->orderedSymbols) {
        if (symbol->kind == SymbolKind::Variable && !symbol->isUsed) {
            report(DiagnosticSeverity::Info, symbol->definitionLocation,
                   symbol->name.size(),
                   "variable '" + symbol->name + "' is declared but never read");
        }
    }
    symbolTable.exitScope();
}

void NameResolver::resolveFunction(const Node& function) {
    const Node* body = findBody(function);
    if (body == nullptr) return;

    Scope* scope = symbolTable.enterScope(ScopeKind::Function, function.text);
    scopeNodes[body] = scope;

    for (const auto& child : function.children) {
        if (!child || child->kind != NodeKind::Param) continue;
        if (child->children.empty() || !child->children[0]) continue;

        warnIfShadowing(*child, "parameter");

        auto symbol = make_shared<Symbol>(
            child->text,
            SymbolKind::Parameter,
            buildType(*child->children[0]),
            scope->id,
            getLocation(*child));
        symbol->isInitialized = true;

        // A duplicate was already reported by checkDuplicateParameters().
        if (symbolTable.declareSymbol(symbol)) {
            bindings[child.get()] = symbol.get();
            declarationNodes[symbol.get()] = child.get();
        }
    }

    // The body shares the scope of the parameters (like C): redeclaring a
    // parameter inside the body is an error.
    for (const auto& statement : body->children) {
        if (statement) resolveNode(*statement);
    }

    exitScopeChecked();
}

void NameResolver::resolveBlock(const Node& block) {
    Scope* scope = symbolTable.enterScope(ScopeKind::Block);
    scopeNodes[&block] = scope;

    for (const auto& child : block.children) {
        if (child) resolveNode(*child);
    }

    exitScopeChecked();
}

void NameResolver::resolveLocalVariable(const Node& declaration) {
    if (declaration.children.empty() || !declaration.children[0]) return;

    resolveTypeExpressions(*declaration.children[0]);

    // The initializer is resolved BEFORE the variable is declared, so
    // "x: integer = x;" refers to an outer x (or is an undeclared-name error).
    if (hasInitializer(declaration)) resolveNode(*declaration.children[1]);

    warnIfShadowing(declaration, "variable");

    auto symbol = make_shared<Symbol>(
        declaration.text,
        SymbolKind::Variable,
        buildType(*declaration.children[0]),
        symbolTable.getCurrentScope()->id,
        getLocation(declaration));

    // Arrays are tracked as a whole: element assignments are not followed.
    symbol->isInitialized =
        hasInitializer(declaration) || symbol->type.kind == TypeKind::Array;

    if (symbolTable.declareSymbol(symbol)) {
        bindings[&declaration] = symbol.get();
        declarationNodes[symbol.get()] = &declaration;
        return;
    }

    const Symbol* previous = symbolTable.lookupLocal(declaration.text);
    if (previous != nullptr) reportRedeclaration(declaration, *previous);
}

void NameResolver::resolveIdentifier(const Node& node, bool isWrite) {
    Symbol* symbol = symbolTable.lookup(node.text);

    if (symbol == nullptr) {
        reportAt(DiagnosticSeverity::Error, node,
                 "use of undeclared identifier '" + node.text + "'");
        return;
    }

    bindings[&node] = symbol;

    const bool isGlobal = symbol->scope == symbolTable.getGlobalScope();
    const bool declaredLater = symbol->definitionLocation.offset > node.offset;

    if (isGlobal && symbol->kind == SymbolKind::Variable) {
        if (symbol == currentGlobalInitializer) {
            reportAt(DiagnosticSeverity::Error, node,
                     "'" + node.text + "' is used in its own initializer");
        } else if (declaredLater) {
            reportAt(DiagnosticSeverity::Error, node,
                     "use of '" + node.text + "' before its declaration (declared at " +
                     locText(symbol->definitionLocation) + ")");
        }
    }
    else if (isGlobal && symbol->kind == SymbolKind::Function &&
             !options.allowForwardFunctionReference && declaredLater) {
        reportAt(DiagnosticSeverity::Error, node,
                 "use of function '" + node.text + "' before its declaration (declared at " +
                 locText(symbol->definitionLocation) + ")");
    }

    symbol->references.push_back(getLocation(node));

    if (isWrite) {
        symbol->isInitialized = true;
        return;
    }

    symbol->isUsed = true;

    if (symbol->kind == SymbolKind::Variable && !isGlobal &&
        !symbol->isInitialized && warnedUninitialized.insert(symbol).second) {
        reportAt(DiagnosticSeverity::Warning, node,
                 "variable '" + node.text + "' is used before being initialized");
    }
}

void NameResolver::resolveNode(const Node& node) {
    switch (node.kind) {
        case NodeKind::Block:
            resolveBlock(node);
            return;

        case NodeKind::VarDecl:
            resolveLocalVariable(node);
            return;

        case NodeKind::FuncDecl:
            reportAt(DiagnosticSeverity::Error, node,
                     "function '" + node.text +
                     "' can only be declared at global scope");
            for (const auto& child : node.children) {
                if (child && child->kind == NodeKind::TypeSpec) {
                    resolveTypeExpressions(*child);
                }
            }
            resolveFunction(node);
            return;

        case NodeKind::Identifier:
            resolveIdentifier(node, false);
            return;

        case NodeKind::AssignExpr:
            if (node.children.size() == 2 && node.children[0] && node.children[1]) {
                // The value is evaluated first: "x = x + 1" reads x before it
                // has been assigned.
                resolveNode(*node.children[1]);

                if (node.children[0]->kind == NodeKind::Identifier) {
                    resolveIdentifier(*node.children[0], true);
                } else {
                    resolveNode(*node.children[0]);
                }
                return;
            }
            break;

        default:
            break;
    }

    for (const auto& child : node.children) {
        if (child) resolveNode(*child);
    }
}

void NameResolver::reportUndefinedPrototypes() {
    const Scope* global = symbolTable.getGlobalScope();

    for (const Symbol* symbol : global->orderedSymbols) {
        if (symbol->kind == SymbolKind::Function &&
            !symbol->isDefined && symbol->isUsed) {
            report(DiagnosticSeverity::Warning, symbol->definitionLocation,
                   symbol->name.size(),
                   "function '" + symbol->name +
                   "' is declared and used but never defined");
        }
    }
}
