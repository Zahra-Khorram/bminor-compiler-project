#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "AST.h"
#include "Highlighter.h"
#include "Lexer.h"
#include "Parser.h"

using namespace std;

static void usage(const char* program) {
    cerr << "Usage: " << program << " <file.bminor> [options]\n"
         << "  --tokens        print the token stream\n"
         << "  --ast           print the abstract syntax tree\n"
         << "  --html <file>   write highlighted HTML to <file>\n"
         << "  --no-ansi       do not print the ANSI-highlighted source\n";
}

int main(int argc, char** argv) {
    string path, htmlPath;
    bool showTokens = false, showAst = false, showAnsi = true;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--tokens")       showTokens = true;
        else if (arg == "--ast")     showAst = true;
        else if (arg == "--no-ansi") showAnsi = false;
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

    Highlighter highlighter(source, tokens, ast.get());

    if (showAnsi) cout << highlighter.toANSI() << "\n";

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

    for (const string& e : lexer.getErrors()) cerr << e << "\n";
    parser.printErrors();

    size_t total = lexer.getErrors().size() + parser.getErrors().size();
    if (total > 0) {
        cerr << total << " error(s) found.\n";
    }
    if (outputError) return 2;
    return total > 0 ? 1 : 0;
}
