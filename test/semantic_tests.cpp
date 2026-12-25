// Unit tests for phase 2 (symbol table, scopes, name resolution, symbol info).
// No external framework: build with CMake (target semantic_tests), or by hand:
//   g++ -std=c++17 -Iinclude test/semantic_tests.cpp src/Lexer.cpp src/Parser.cpp
//       src/AST.cpp src/NameResolver.cpp src/SymbolQuery.cpp -o semantic_tests

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "AST.h"
#include "Lexer.h"
#include "NameResolver.h"
#include "Parser.h"
#include "SymbolQuery.h"
#include "TypeUtils.h"

#ifndef BMINOR_TEST_DIR
#define BMINOR_TEST_DIR "test"
#endif

using namespace std;

static int checks = 0;
static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            ++failures;                                                      \
            cerr << "  FAIL line " << __LINE__ << ": " #cond "\n";           \
        }                                                                    \
    } while (0)

template <typename A, typename B>
static void checkEq(const A& a, const B& b, int line, const char* text) {
    ++checks;
    if (!(a == b)) {
        ++failures;
        cerr << "  FAIL line " << line << ": " << text << "  (got '" << a
             << "', expected '" << b << "')\n";
    }
}
#define CHECK_EQ(a, b) checkEq((a), (b), __LINE__, #a " == " #b)

static int n(size_t value) { return static_cast<int>(value); }

// Runs the whole pipeline on a source string.
struct Analysis {
    string source;
    vector<Token> tokens;
    NodePtr ast;
    size_t syntaxErrors = 0;
    NameResolver resolver;
    unique_ptr<SymbolQuery> query;

    explicit Analysis(const string& text, ResolverOptions options = ResolverOptions())
        : source(text), resolver(options) {
        Lexer lexer(source, "test.bminor", true);
        tokens = lexer.tokenize();
        Parser parser(tokens);
        ast = parser.parseProgram();
        syntaxErrors = lexer.getErrors().size() + parser.getErrors().size();
        resolver.resolve(*ast, "test.bminor");
        query.reset(new SymbolQuery(resolver, source, tokens));
    }

    int count(DiagnosticSeverity severity) const {
        int total = 0;
        for (const auto& d : resolver.getDiagnostics()) {
            if (d.severity == severity) total++;
        }
        return total;
    }
    int errors() const   { return count(DiagnosticSeverity::Error); }
    int warnings() const { return count(DiagnosticSeverity::Warning); }
    int infos() const    { return count(DiagnosticSeverity::Info); }

    const SemanticDiagnostic* find(DiagnosticSeverity severity, const string& part) const {
        for (const auto& d : resolver.getDiagnostics()) {
            if (d.severity == severity && d.message.find(part) != string::npos) return &d;
        }
        return nullptr;
    }

    const Symbol* global(const string& name) const {
        return resolver.getSymbolTable().getGlobalScope()->findLocal(name);
    }

    vector<string> names(const vector<const Symbol*>& symbols) const {
        vector<string> out;
        for (const Symbol* s : symbols) out.push_back(s->name);
        return out;
    }
};

static bool at(const SemanticDiagnostic* d, int line, int column) {
    return d != nullptr && d->line == line && d->column == column;
}

// ------------------------------------------------------------------ scopes

static void test_global_and_local_shadowing() {
    Analysis a(R"(x: integer = 10;
main: function integer () = {
    x: integer = 20;
    if (x > 0) {
        print x;
    }
    return 0;
}
)");
    CHECK_EQ(a.syntaxErrors, size_t(0));
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 1);
    CHECK_EQ(a.infos(), 0);
    CHECK(at(a.find(DiagnosticSeverity::Warning, "shadows"), 3, 5));

    // Both uses of x (inside the if-block and in its condition) bind to the
    // function-scope x declared at 3:5, NOT to the global x.
    const Symbol* inBlock = a.query->symbolAt(5, 15);
    const Symbol* inCondition = a.query->symbolAt(4, 9);
    CHECK(inBlock != nullptr && inCondition != nullptr);
    if (inBlock && inCondition) {
        CHECK(inBlock == inCondition);
        CHECK(inBlock->scope->kind == ScopeKind::Function);
        CHECK_EQ(inBlock->definitionLocation.line, 3);
        CHECK(inBlock != a.global("x"));
    }
    CHECK_EQ(n(a.global("x")->references.size()), 0);   // global x is never used
}

static void test_block_scope_ends_and_siblings_are_independent() {
    Analysis a(R"(f: function void () = {
    { a: integer = 1; print a; }
    { a: integer = 2; print a; }
    print a;
}
)");
    CHECK_EQ(a.errors(), 1);                 // only the use after the blocks
    CHECK_EQ(a.warnings(), 0);               // sibling blocks never shadow each other
    CHECK(at(a.find(DiagnosticSeverity::Error, "undeclared identifier 'a'"), 4, 11));
}

static void test_nested_shadowing() {
    Analysis a(R"(g: function void () = {
    v: integer = 1;
    {
        v: integer = 2;
        print v;
    }
    print v;
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Warning, "shadows"), 4, 9));
    const Symbol* inner = a.query->symbolAt(5, 15);
    const Symbol* outer = a.query->symbolAt(7, 11);
    CHECK(inner != nullptr && outer != nullptr && inner != outer);
    if (inner && outer) {
        CHECK_EQ(inner->definitionLocation.line, 4);
        CHECK_EQ(outer->definitionLocation.line, 2);
    }
}

static void test_parameters() {
    Analysis a(R"(g: integer = 1;
f: function integer (g: integer, h: integer) = {
    h: integer = 2;
    return g + h;
}
)");
    CHECK_EQ(a.errors(), 1);
    const SemanticDiagnostic* redecl = a.find(DiagnosticSeverity::Error, "redeclaration of 'h'");
    CHECK(at(redecl, 3, 5));
    CHECK(redecl && redecl->message.find("2:34") != string::npos);   // previous declaration
    CHECK(at(a.find(DiagnosticSeverity::Warning, "parameter 'g' shadows"), 2, 22));

    // return g + h binds g to the PARAMETER, not to the global.
    const Symbol* g = a.query->symbolAt(4, 12);
    CHECK(g != nullptr && g->kind == SymbolKind::Parameter);
}

static void test_duplicate_parameter_names() {
    Analysis a(R"(f: function integer (a: integer, a: integer);
)");
    CHECK_EQ(a.errors(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Error, "duplicate parameter 'a'"), 1, 34));
}

// --------------------------------------------------------- redeclarations

static void test_redeclarations() {
    Analysis a(R"(x: integer = 1;
x: integer = 2;
y: integer;
y: function integer ();
f: function void ();
f: integer;
)");
    CHECK_EQ(a.errors(), 3);
    const SemanticDiagnostic* d1 = a.find(DiagnosticSeverity::Error, "redeclaration of 'x'");
    CHECK(at(d1, 2, 1));
    CHECK(d1 && d1->message.find("previous declaration at 1:1") != string::npos);
    CHECK(at(a.find(DiagnosticSeverity::Error, "'y' redeclared as a different kind"), 4, 1));
    CHECK(at(a.find(DiagnosticSeverity::Error, "'f' redeclared as a different kind"), 6, 1));

    // The first declaration is the one that stays in the table.
    CHECK(a.global("x") != nullptr && a.global("x")->definitionLocation.line == 1);
    CHECK(a.global("y")->kind == SymbolKind::Variable);
    CHECK(a.global("f")->kind == SymbolKind::Function);
}

static void test_local_redeclaration_vs_other_scopes() {
    Analysis a(R"(f: function void () = {
    a: integer = 1;
    a: integer = 2;
    { a: integer = 3; print a; }
    print a;
}
)");
    CHECK_EQ(a.errors(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Error, "redeclaration of 'a'"), 3, 5));
    CHECK_EQ(a.warnings(), 1);                                    // the inner a shadows
    CHECK(at(a.find(DiagnosticSeverity::Warning, "shadows"), 4, 7));
}

// ------------------------------------- prototypes, definitions, forward refs

static const char* forwardSource = R"(square: function integer (n: integer);
main: function integer () = {
    return square(3) + later(4);
}
square: function integer (m: integer) = {
    return m * m;
}
later: function integer (k: integer) = {
    return k;
}
)";

static void test_prototype_then_definition_and_forward_reference() {
    Analysis a(forwardSource);
    CHECK_EQ(a.syntaxErrors, size_t(0));
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 0);

    const Symbol* square = a.global("square");
    CHECK(square != nullptr && square->kind == SymbolKind::Function);
    if (square) {
        CHECK(square->isDefined);
        CHECK_EQ(square->definitionLocation.line, 1);      // first declaration = prototype
        CHECK_EQ(square->bodyLocation.line, 5);             // body location
        CHECK_EQ(typeutil::typeToString(square->type), string("(integer) -> integer"));
        CHECK_EQ(n(square->references.size()), 1);
    }

    // The call that precedes the definition binds to the SAME symbol as the
    // prototype and the definition.
    CHECK(a.query->symbolAt(3, 12) == square);
    CHECK(a.query->symbolAt(1, 1) == square);
    CHECK(a.query->symbolAt(5, 1) == square);

    // Calling a function that is only defined later is allowed by default.
    const Symbol* later = a.global("later");
    CHECK(later != nullptr && later->isDefined);
    CHECK(a.query->symbolAt(3, 24) == later);

    // Parameter names of the prototype are not symbols; those of the
    // definition are (scope [square] holds m, not n).
    bool foundM = false, foundN = false;
    for (const auto& child : a.resolver.getSymbolTable().getGlobalScope()->children) {
        if (child->name == "square") {
            foundM = child->findLocal("m") != nullptr;
            foundN = child->findLocal("n") != nullptr;
        }
    }
    CHECK(foundM);
    CHECK(!foundN);
}

static void test_strict_forward_mode() {
    ResolverOptions strict;
    strict.allowForwardFunctionReference = false;
    Analysis a(forwardSource, strict);

    CHECK_EQ(a.errors(), 1);   // `later` is used before any declaration; `square` has a prototype
    CHECK(at(a.find(DiagnosticSeverity::Error, "use of function 'later' before its declaration"), 3, 24));
}

static void test_mutual_recursion_with_prototype() {
    Analysis a(R"(isOdd: function boolean (n: integer);
isEven: function boolean (n: integer) = {
    if (n == 0) return true;
    return isOdd(n - 1);
}
isOdd: function boolean (n: integer) = {
    if (n == 0) return false;
    return isEven(n - 1);
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 0);
    CHECK(a.global("isOdd")->isDefined && a.global("isEven")->isDefined);
    CHECK_EQ(n(a.global("isOdd")->references.size()), 1);
    CHECK_EQ(n(a.global("isEven")->references.size()), 1);
}

static void test_prototype_definition_conflicts() {
    Analysis a(R"(f: function integer (a: integer);
f: function integer (a: boolean) = { return 1; }
g: function integer ();
g: function boolean ();
h: function integer () = { return 1; }
h: function integer () = { return 2; }
k: function integer (x: integer);
k: function integer (y: integer);
)");
    CHECK_EQ(a.errors(), 3);
    CHECK(at(a.find(DiagnosticSeverity::Error, "conflicting declaration of function 'f'"), 2, 1));
    CHECK(at(a.find(DiagnosticSeverity::Error, "conflicting declaration of function 'g'"), 4, 1));
    const SemanticDiagnostic* redef = a.find(DiagnosticSeverity::Error, "redefinition of function 'h'");
    CHECK(at(redef, 6, 1));
    CHECK(redef && redef->message.find("previously defined at 5:1") != string::npos);
    // Identical prototypes that only differ in parameter NAMES are fine.
    CHECK_EQ(n(a.global("k")->type.parameterTypes.size()), 1);
    CHECK(!a.global("h")->isDefined == false);
}

static void test_prototype_used_but_never_defined() {
    Analysis a(R"(ext: function integer (v: integer);
main: function integer () = {
    return ext(1);
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Warning, "declared and used but never defined"), 1, 1));
}

static void test_nested_function_is_rejected() {
    Analysis a(R"(main: function void () = {
    inner: function void () = { }
}
)");
    CHECK_EQ(a.errors(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Error, "can only be declared at global scope"), 2, 5));
}

// ---------------------------------------------------- globals and ordering

static void test_global_use_before_declaration() {
    Analysis a(R"(f: function integer () = {
    return g;
}
g: integer = 5;
a: integer = a2;
a2: integer = 1;
b: integer = b + 1;
)");
    CHECK_EQ(a.errors(), 3);
    CHECK(at(a.find(DiagnosticSeverity::Error, "use of 'g' before its declaration"), 2, 12));
    CHECK(at(a.find(DiagnosticSeverity::Error, "use of 'a2' before its declaration"), 5, 14));
    CHECK(at(a.find(DiagnosticSeverity::Error, "own initializer"), 6, 14) ||
          at(a.find(DiagnosticSeverity::Error, "own initializer"), 7, 14));
}

static void test_global_declared_before_use_is_fine() {
    Analysis a(R"(limit: integer = 10;
f: function integer () = {
    return limit;
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 0);
    CHECK_EQ(n(a.global("limit")->references.size()), 1);
}

static void test_undeclared_identifiers() {
    Analysis a(R"(main: function integer () = {
    y = 5;
    return z + y;
}
)");
    CHECK_EQ(a.errors(), 3);
    CHECK(at(a.find(DiagnosticSeverity::Error, "'y'"), 2, 5));
    CHECK(at(a.find(DiagnosticSeverity::Error, "'z'"), 3, 12));
    for (const auto& d : a.resolver.getDiagnostics()) {
        CHECK_EQ(d.length, size_t(1));
        CHECK_EQ(d.fileName, string("test.bminor"));
    }
    // The error strings carry the file name and position.
    CHECK_EQ(a.resolver.getErrors()[0],
             string("test.bminor:2:5: semantic error: use of undeclared identifier 'y'"));
}

static void test_local_initializer_does_not_see_the_new_variable() {
    Analysis a(R"(f: function void () = {
    x: integer = x;
    print x;
}
)");
    CHECK_EQ(a.errors(), 1);                 // the initializer's x is undeclared
    CHECK(at(a.find(DiagnosticSeverity::Error, "undeclared identifier 'x'"), 2, 18));
}

static void test_array_size_expressions() {
    Analysis a(R"(N: integer = 3;
a: array [N] integer;
b: array [M] integer;
c: array [3] integer;
f: function void (p: array [N] integer) = { }
)");
    CHECK_EQ(a.errors(), 1);
    CHECK(at(a.find(DiagnosticSeverity::Error, "undeclared identifier 'M'"), 3, 11));
    CHECK_EQ(n(a.global("N")->references.size()), 2);          // used by a and by p
    CHECK_EQ(typeutil::typeToString(a.global("c")->type), string("array [3] integer"));
    CHECK_EQ(typeutil::typeToString(a.global("a")->type), string("array [] integer"));
}

// -------------------------------------------------- init / unused tracking

static void test_initialization_and_usage_tracking() {
    Analysis a(R"(main: function integer () = {
    a: integer;
    b: integer;
    c: integer;
    d: integer = 1;
    e: integer;
    print a;
    b = 2;
    c = c + 1;
    e = 3;
    print e;
    return 0;
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 2);
    CHECK_EQ(a.infos(), 2);
    CHECK(at(a.find(DiagnosticSeverity::Warning, "'a' is used before being initialized"), 7, 11));
    CHECK(at(a.find(DiagnosticSeverity::Warning, "'c' is used before being initialized"), 9, 9));
    CHECK(at(a.find(DiagnosticSeverity::Info, "'b' is declared but never read"), 3, 5));
    CHECK(at(a.find(DiagnosticSeverity::Info, "'d' is declared but never read"), 5, 5));
}

static void test_unused_rules() {
    Analysis a(R"(unusedGlobal: integer = 1;
f: function void (unusedParam: integer) = { }
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 0);
    CHECK_EQ(a.infos(), 0);            // only LOCAL variables are reported
}

static void test_arrays_and_element_assignment() {
    Analysis a(R"(f: function integer () = {
    v: array [3] integer;
    v[0] = 1;
    return v[0];
}
)");
    CHECK_EQ(a.errors(), 0);
    CHECK_EQ(a.warnings(), 0);
    CHECK_EQ(a.infos(), 0);
}

// -------------------------------------------------- symbol information API

static const char* completionSource = R"(g: integer = 1;
sum: function integer (a: integer, b: integer) = {
    result: integer = a + b;
    res
}
)";

static void test_completion_and_visibility() {
    Analysis a(completionSource);

    // Spec example: prefix "res" at the end of line 4 offers only `result`.
    auto offered = a.query->complete(4, 8, "res");
    CHECK_EQ(n(offered.size()), 1);
    if (offered.size() == 1) {
        CHECK_EQ(offered[0]->name, string("result"));
        CHECK(offered[0]->kind == SymbolKind::Variable);
        CHECK_EQ(a.query->describe(*offered[0]).type, string("integer"));
    }

    // Innermost scope first, declaration order inside a scope.
    CHECK(a.names(a.query->visibleSymbols(4, 8)) ==
          (vector<string>{"a", "b", "result", "g", "sum"}));

    // Inside its own initializer `result` is not visible yet.
    CHECK(a.names(a.query->visibleSymbols(3, 24)) ==
          (vector<string>{"a", "b", "g", "sum"}));

    // Outside the function only globals exist (parameters/locals are out of scope).
    CHECK(a.names(a.query->visibleSymbols(6, 1)) == (vector<string>{"g", "sum"}));
    // Before its own declaration ends, the global g is not visible yet.
    CHECK(a.names(a.query->visibleSymbols(1, 1)) == (vector<string>{"sum"}));
    CHECK(a.names(a.query->visibleSymbols(1, 16)) == (vector<string>{"g", "sum"}));

    // Case-insensitive prefix, and an empty prefix returns everything.
    CHECK_EQ(n(a.query->complete(4, 8, "RES").size()), 1);
    CHECK_EQ(n(a.query->complete(4, 8, "").size()), 5);
    CHECK_EQ(n(a.query->complete(4, 8, "zzz").size()), 0);
}

static void test_visibility_of_sibling_blocks_and_later_declarations() {
    Analysis a(R"(main: function void () = {
    { inner: integer = 1; print inner; }
    out: integer = 2;
    print out;
}
)");
    CHECK(a.names(a.query->visibleSymbols(2, 38)) == (vector<string>{"inner", "main"}));
    CHECK(a.names(a.query->visibleSymbols(4, 14)) == (vector<string>{"out", "main"}));
}

static void test_shadowed_names_are_listed_once() {
    Analysis a(R"(v: integer = 1;
f: function void () = {
    v: integer = 2;
    print v;
}
)");
    auto visible = a.query->visibleSymbols(4, 12);
    CHECK_EQ(n(visible.size()), 2);                           // v (local), f
    if (!visible.empty()) CHECK(visible[0]->scope->kind == ScopeKind::Function);
}

static void test_completion_in_incomplete_code() {
    // The closing braces are missing: scopes must still be found.
    Analysis a(string("main: function void () = {\n") +
               "    x: integer = 1;\n" +
               "    if (x > 0) {\n" +
               "        y: integer = 2;\n" +
               "        ");
    CHECK(a.query->scopeAt(5, 9)->kind == ScopeKind::Block);
    CHECK(a.names(a.query->visibleSymbols(5, 9)) == (vector<string>{"y", "x", "main"}));
}

static void test_hover_information() {
    Analysis a(completionSource);

    string fn = a.query->hover(2, 1);                      // on the declaration
    CHECK(fn.find("function 'sum': (integer, integer) -> integer") != string::npos);
    CHECK(fn.find("declared at 2:1") != string::npos);
    CHECK(fn.find("defined at 2:1") != string::npos);

    string param = a.query->hover(3, 23);                   // `a` in "a + b"
    CHECK(param.find("parameter 'a': integer") != string::npos);
    CHECK(param.find("function scope 'sum'") != string::npos);
    CHECK(param.find("references: 1") != string::npos);

    CHECK(a.query->hover(1, 20) == "");                     // nothing under the caret
    CHECK(a.query->symbolAt(3, 5) != nullptr);              // the declaration of `result`
    CHECK(a.query->hover(3, 11) == "");  // immediately after `result`
    CHECK(a.query->hover(3, 24) == "");  // immediately after parameter use `a`
    CHECK(a.query->hover(3, 23).find("parameter 'a'") != string::npos);
}

static void test_table_dump() {
    Analysis a(forwardSource);
    ostringstream out;
    printSymbolTable(a.resolver.getSymbolTable(), out);
    string text = out.str();
    CHECK(text.find("Global Scope") != string::npos);
    CHECK(text.find("[function] 'square' : (integer) -> integer  defined at 1:1 (body at 5:1)") != string::npos);
    CHECK(text.find("Function Scope [main]") != string::npos);
}

// ------------------------------------------------- robustness / regression

static void test_resolver_can_be_reused() {
    Analysis a(forwardSource);
    int errorsBefore = a.errors();
    size_t symbolsBefore = a.resolver.getSymbolTable().getGlobalScope()->orderedSymbols.size();
    a.resolver.resolve(*a.ast, "again.bminor");
    CHECK_EQ(a.errors(), errorsBefore);
    CHECK_EQ(n(a.resolver.getSymbolTable().getGlobalScope()->orderedSymbols.size()), n(symbolsBefore));
}

static void test_diagnostics_are_sorted_by_position() {
    Analysis a(R"(main: function integer () = {
    unused: integer = 1;
    return zzz;
}
)");
    const auto& all = a.resolver.getDiagnostics();
    for (size_t i = 1; i < all.size(); i++) {
        CHECK(all[i - 1].line < all[i].line ||
              (all[i - 1].line == all[i].line && all[i - 1].column <= all[i].column));
    }
}

static string readFile(const string& path, bool& ok) {
    ifstream in(path, ios::binary);
    ok = static_cast<bool>(in);
    stringstream buffer;
    if (ok) buffer << in.rdbuf();
    return buffer.str();
}

static void test_project_sample_files() {
    bool ok = false;
    string valid = readFile(string(BMINOR_TEST_DIR) + "/valid.bminor", ok);
    if (!ok) {
        cerr << "  (skipped: " << BMINOR_TEST_DIR << "/valid.bminor not found)\n";
        return;
    }
    Analysis good(valid);
    CHECK_EQ(good.syntaxErrors, size_t(0));
    CHECK_EQ(good.errors(), 0);                      // phase-1 sample still analyses cleanly

    // Files with lexical / syntax errors must not crash the semantic phase.
    for (const char* name : {"lexer_errors.bminor", "parser_errors.bminor",
                             "semantic_errors.bminor"}) {
        string text = readFile(string(BMINOR_TEST_DIR) + "/" + name, ok);
        if (!ok) continue;
        Analysis broken(text);
        CHECK(broken.syntaxErrors > 0 || broken.errors() > 0);
    }

    bool found = false;
    string bad = readFile(string(BMINOR_TEST_DIR) + "/semantic_errors.bminor", found);
    if (found) {
        Analysis a(bad);
        CHECK_EQ(a.syntaxErrors, size_t(0));
        CHECK(a.errors() >= 5);
        CHECK(a.warnings() >= 1);
    }
}

static void test_garbage_inputs_do_not_crash() {
    const vector<string> inputs = {
        "", "}", "{{{{", "x:", "x: function", "f: function integer ( ) = { if (",
        "\"", "'", "/*", "a: integer = {1,2", "x: integer = 1 + + ;",
        "f: function void () = { x: array [ ] ; }",
        "f: function void () = { 1 = 2; }",
        "main: function void () = { f(g(h(; }",
        "a: array [3] array [2] integer;\nb: function void (c: function void ());\n"};

    for (const string& text : inputs) {
        Analysis a(text);
        (void)a.query->visibleSymbols(1, 1);
        (void)a.query->hover(1, 1);
        CHECK(true);      // reaching this line without crashing is the test
    }
}

static void test_type_utils() {
    Type intType(TypeKind::Integer);
    Type boolType(TypeKind::Boolean);
    CHECK(typeutil::typesEqual(intType, Type(TypeKind::Integer)));
    CHECK(!typeutil::typesEqual(intType, boolType));
    CHECK(typeutil::typesEqual(Type::makeArray(intType, 3), Type::makeArray(intType)));
    CHECK(!typeutil::typesEqual(Type::makeArray(intType), Type::makeArray(boolType)));

    Type f1 = Type::makeFunction(intType, {intType, boolType});
    Type f2 = Type::makeFunction(intType, {intType, boolType});
    Type f3 = Type::makeFunction(intType, {intType});
    CHECK(typeutil::typesEqual(f1, f2));
    CHECK(!typeutil::typesEqual(f1, f3));
    CHECK_EQ(typeutil::typeToString(f1), string("(integer, boolean) -> integer"));
    CHECK(typeutil::containsError(Type::makeArray(Type(TypeKind::Error))));
    CHECK(!typeutil::containsError(f1));
}

#define RUN(test)                                              \
    do {                                                       \
        int before = failures;                                 \
        test();                                                \
        cout << (failures == before ? "PASS " : "FAIL ")       \
             << #test << "\n";                                 \
    } while (0)

int main() {
    RUN(test_global_and_local_shadowing);
    RUN(test_block_scope_ends_and_siblings_are_independent);
    RUN(test_nested_shadowing);
    RUN(test_parameters);
    RUN(test_duplicate_parameter_names);
    RUN(test_redeclarations);
    RUN(test_local_redeclaration_vs_other_scopes);
    RUN(test_prototype_then_definition_and_forward_reference);
    RUN(test_strict_forward_mode);
    RUN(test_mutual_recursion_with_prototype);
    RUN(test_prototype_definition_conflicts);
    RUN(test_prototype_used_but_never_defined);
    RUN(test_nested_function_is_rejected);
    RUN(test_global_use_before_declaration);
    RUN(test_global_declared_before_use_is_fine);
    RUN(test_undeclared_identifiers);
    RUN(test_local_initializer_does_not_see_the_new_variable);
    RUN(test_array_size_expressions);
    RUN(test_initialization_and_usage_tracking);
    RUN(test_unused_rules);
    RUN(test_arrays_and_element_assignment);
    RUN(test_completion_and_visibility);
    RUN(test_visibility_of_sibling_blocks_and_later_declarations);
    RUN(test_shadowed_names_are_listed_once);
    RUN(test_completion_in_incomplete_code);
    RUN(test_hover_information);
    RUN(test_table_dump);
    RUN(test_resolver_can_be_reused);
    RUN(test_diagnostics_are_sorted_by_position);
    RUN(test_project_sample_files);
    RUN(test_garbage_inputs_do_not_crash);
    RUN(test_type_utils);

    cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
