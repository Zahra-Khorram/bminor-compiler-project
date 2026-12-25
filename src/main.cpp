#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <utility>

#include "AST.h"
#include "CompletionService.h"
#include "Highlighter.h"
#include "Lexer.h"
#include "NameResolver.h"
#include "Parser.h"
#include "SymbolQuery.h"
#include "TypeChecker.h"
#include "Symbol.h"

using namespace std;

static std::string jsonEscape(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size() + 8);
    for (unsigned char ch : value) {
        switch (ch) {
            case '\"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\b': escaped += "\\b"; break;
            case '\f': escaped += "\\f"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default:
                if (ch < 0x20) {
                    const char hex[] = "0123456789abcdef";
                    escaped += "\\u00";
                    escaped += hex[(ch >> 4) & 0x0f];
                    escaped += hex[ch & 0x0f];
                } else {
                    escaped += static_cast<char>(ch);
                }
        }
    }
    return escaped;
}

static const char* severityName(DiagnosticSeverity severity) {
    switch (severity) {
        case DiagnosticSeverity::Error: return "error";
        case DiagnosticSeverity::Warning: return "warning";
        case DiagnosticSeverity::Info: return "info";
    }
    return "error";
}

static bool startsWithIgnoreCase(const std::string& value,
                                 const std::string& prefix) {
    if (prefix.size() > value.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(value[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) return false;
    }
    return true;
}

static void usage(const char* program) {
    cerr << "Usage: " << program << " <file.bminor> [options]\n"
         << "  --tokens        print the token stream\n"
         << "  --ast           print the abstract syntax tree\n"
         << "  --html <file>   write highlighted HTML to <file>\n"
         << "  --no-ansi       do not print the ANSI-highlighted source\n"
         << "  --symbols       print the symbol table (scope hierarchy)\n"
         << "  --hover L:C     show symbol information at line L, column C\n"
         << "  --complete L:C[:prefix]  list context-aware completions at L:C\n"
         << "  --diagnostics-json  emit structured diagnostics as JSON\n"
         << "  --strict-forward  functions must be declared before they are used\n";
}

// Parses "L:C" or "L:C:prefix". Returns false on malformed input.
static bool parsePosition(const string& text, int& line, int& column, string* prefix) {
    size_t first = text.find(':');
    if (first == string::npos) return false;
    size_t second = text.find(':', first + 1);

    try {
        line = stoi(text.substr(0, first));
        column = stoi(text.substr(first + 1, second == string::npos
                                                 ? string::npos
                                                 : second - first - 1));
    } catch (...) {
        return false;
    }

    if (prefix != nullptr) {
        *prefix = (second == string::npos) ? "" : text.substr(second + 1);
    }
    return line >= 1 && column >= 1;
}

int main(int argc, char** argv) {
    string path, htmlPath;
    bool showTokens = false, showAst = false, showAnsi = true;
    bool showSymbols = false, strictForward = false;
    bool diagnosticsJson = false;
    string hoverArg, completeArg;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--tokens")       showTokens = true;
        else if (arg == "--ast")     showAst = true;
        else if (arg == "--no-ansi") showAnsi = false;
        else if (arg == "--symbols") showSymbols = true;
        else if (arg == "--strict-forward") strictForward = true;
        else if (arg == "--diagnostics-json") diagnosticsJson = true;
        else if (arg == "--hover" && i + 1 < argc)    hoverArg = argv[++i];
        else if (arg == "--complete" && i + 1 < argc) completeArg = argv[++i];
        else if (arg == "--html" && i + 1 < argc) htmlPath = argv[++i];
        else if (path.empty() && !arg.empty() && arg[0] != '-') path = arg;
        else { usage(argv[0]); return 2; }
    }

    if (path.empty()) { usage(argv[0]); return 2; }

    ifstream in(path, ios::binary);
    if (!in) {
        cerr << "error: cannot open '" << path << "'\n";
        return 2;
    }
    stringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) {
        cerr << "error: failed while reading '" << path << "'\n";
        return 2;
    }
    string source = buffer.str();

    Lexer lexer(source, path, true);
    vector<Token> tokens = lexer.tokenize();

    Parser parser(tokens);
    NodePtr ast = parser.parseProgram();

    // Semantic phase: symbol table, scopes and name resolution. It also runs
    // on partially valid programs (the parser has already recovered).
    ResolverOptions resolverOptions;
    resolverOptions.allowForwardFunctionReference = !strictForward;
    NameResolver resolver(resolverOptions);
    resolver.resolve(*ast, path);

    // Semantic phase: type checking uses the symbols resolved above.
    TypeChecker typeChecker([&resolver](const Node& node) -> std::optional<Type> {
        Symbol* symbol = resolver.symbolFor(node);
        if (!symbol) {
            // NameResolver already reports unresolved identifiers.
            // Error prevents duplicate and cascading type diagnostics.
            return Type(TypeKind::Error);
        }
        return symbol->type;
    });
    typeChecker.check(*ast);

    if (showTokens) {
        for (const Token& t : tokens) {
            if (t.type == TokenType::Comment) continue;
            cout << t.line << ":" << t.column << "\t" << tokenTypeName(t.type);
            if (t.type != TokenType::EndOfFile) cout << "('" << t.lexeme << "')";
            cout << "\n";
        }
        cout << "\n";
    }

    if (showAst) {
        printAST(*ast, cout);
        cout << "\n";
    }

    if (showSymbols) {
        printSymbolTable(resolver.getSymbolTable(), cout);
        cout << "\n";
    }

    SymbolQuery query(resolver, source, tokens);

    if (!hoverArg.empty()) {
        int line = 0, column = 0;
        if (!parsePosition(hoverArg, line, column, nullptr)) {
            cerr << "error: --hover expects L:C\n";
            return 2;
        }

        string hoverText = query.hover(line, column);
        if (hoverText.empty())
            cout << "no symbol at " << line << ":" << column << "\n";
        else
            cout << hoverText;
        cout << "\n";
    }

    if (!completeArg.empty()) {
        int line = 0, column = 0;
        string prefix;

        if (!parsePosition(completeArg, line, column, &prefix)) {
            cerr << "error: --complete expects L:C[:prefix]\n";
            return 2;
        }

        CompletionService completionService;
        CompletionResult completion =
            completionService.completeAt(source, path, line, column);

        if (!prefix.empty()) {
            completion.context.prefix = prefix;
            auto& items = completion.candidates;
            items.erase(
                std::remove_if(items.begin(), items.end(),
                    [&prefix](const CompletionCandidate& candidate) {
                        return !startsWithIgnoreCase(candidate.name, prefix);
                    }),
                items.end()
            );
        }

        cout << "Completions at " << line << ":" << column;
        if (!completion.context.prefix.empty())
            cout << " | prefix: \"" << completion.context.prefix << "\"";
        cout << "\n\n";

        if (completion.candidates.empty()) {
            cout << "No matching completions found.\n";
        } else {
            auto kindName = [](CompletionCandidateKind kind) {
                switch (kind) {
                    case CompletionCandidateKind::Variable: return "Variable";
                    case CompletionCandidateKind::Function: return "Function";
                    case CompletionCandidateKind::Type: return "Type";
                    case CompletionCandidateKind::Keyword: return "Keyword";
                    case CompletionCandidateKind::Constant: return "Constant";
                }
                return "Unknown";
            };

            cout << left
                 << setw(24) << "LABEL"
                 << setw(14) << "KIND"
                 << "DETAILS\n";
            cout << string(72, '-') << "\n";

            for (const CompletionCandidate& candidate : completion.candidates) {
                string details;

                if (candidate.kind == CompletionCandidateKind::Keyword) {
                    details = "B-Minor language keyword";
                } else if (candidate.kind == CompletionCandidateKind::Type) {
                    details = "Built-in type";
                } else {
                    details = candidate.typeName;
                    if (!candidate.detail.empty()) {
                        if (!details.empty()) details += " | ";
                        details += candidate.detail;
                    }
                    if (details.empty()) details = "-";
                }

                cout << left
                     << setw(24) << candidate.name
                     << setw(14) << kindName(candidate.kind)
                     << details << "\n";
            }
        }

        return 0;
    }
    Highlighter highlighter(source, tokens, ast.get());

    if (showAnsi && !diagnosticsJson) cout << highlighter.toANSI() << "\n";

    bool outputError = false;
    if (!htmlPath.empty()) {
        ofstream out(htmlPath, ios::binary);
        if (!out) {
            cerr << "error: cannot create HTML output file '" << htmlPath << "'\n";
            outputError = true;
        } else {
            out << highlighter.toHTML(path);
            out.close();
            if (!out) {
                cerr << "error: failed while writing HTML output file '" << htmlPath << "'\n";
                outputError = true;
            } else {
                cerr << "HTML written to " << htmlPath << "\n";
            }
        }
    }

    auto printDiagnostics = [&](const vector<SemanticDiagnostic>& diagnostics,
                                const string& fallbackFile) {
        for (const SemanticDiagnostic& d : diagnostics) {
            SemanticDiagnostic formatted = d;
            if (formatted.fileName.empty()) formatted.fileName = fallbackFile;
            cerr << formatted.toString() << "\n";
        }
    };

    size_t total = lexer.getErrors().size() + parser.getErrors().size() +
                   resolver.getErrors().size() +
                   typeChecker.getDiagnostics().size();
    size_t notes = resolver.getWarnings().size() + resolver.getInfos().size();

    if (diagnosticsJson) {
        struct DiagnosticRecord {
            std::string phase;
            SemanticDiagnostic diagnostic;
        };
        vector<DiagnosticRecord> records;
        auto append = [&](const vector<SemanticDiagnostic>& items,
                          const string& phase) {
            for (SemanticDiagnostic item : items) {
                if (item.fileName.empty()) item.fileName = path;
                records.push_back({phase, std::move(item)});
            }
        };
        append(lexer.getDiagnostics(), "lexer");
        append(parser.getDiagnostics(), "parser");
        append(resolver.getDiagnostics(), "name_resolution");
        append(typeChecker.getDiagnostics(), "type_checking");
        stable_sort(records.begin(), records.end(),
            [](const DiagnosticRecord& left, const DiagnosticRecord& right) {
                if (left.diagnostic.line != right.diagnostic.line)
                    return left.diagnostic.line < right.diagnostic.line;
                if (left.diagnostic.column != right.diagnostic.column)
                    return left.diagnostic.column < right.diagnostic.column;
                return left.phase < right.phase;
            });

        cout << "[\n";
        for (size_t i = 0; i < records.size(); ++i) {
            const auto& record = records[i];
            const auto& d = record.diagnostic;
            cout << "  {\"severity\": \"" << severityName(d.severity)
                 << "\", \"message\": \"" << jsonEscape(d.message)
                 << "\", \"file\": \"" << jsonEscape(d.fileName)
                 << "\", \"line\": " << d.line
                 << ", \"column\": " << d.column
                 << ", \"length\": " << d.length
                 << ", \"phase\": \"" << record.phase << "\"}";
            if (i + 1 < records.size()) cout << ",";
            cout << "\n";
        }
        cout << "]\n";
        if (outputError) return 2;
        return total > 0 ? 1 : 0;
    }

    printDiagnostics(lexer.getDiagnostics(), path);
    printDiagnostics(parser.getDiagnostics(), path);
    printDiagnostics(resolver.getDiagnostics(), path);
    printDiagnostics(typeChecker.getDiagnostics(), path);

    if (total > 0) {
        cerr << total << " error(s) found.\n";
    }
    if (notes > 0) {
        cerr << resolver.getWarnings().size() << " warning(s), "
             << resolver.getInfos().size() << " info message(s).\n";
    }
    if (outputError) return 2;
    return total > 0 ? 1 : 0;
}
