#include "CompletionContext.h"
#include "Lexer.h"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    const std::string source = "integer counter = 10;";

    Lexer lexer(source, "test.bminor");
    std::vector<Token> tokens = lexer.tokenize();

    CompletionContextAnalyzer analyzer(source, tokens);

    // Cursor after "cou" in "counter".
    CompletionContext context = analyzer.analyze(1, 12);

    assert(context.kind == CompletionContextKind::Identifier);
    assert(context.prefix == "cou");
    assert(context.offset == 11);

    // Cursor after the complete identifier.
    context = analyzer.analyze(1, 16);

    assert(context.kind == CompletionContextKind::Identifier);
    assert(context.prefix == "counter");

    // Cursor inside the integer literal must not be an identifier.
    context = analyzer.analyze(1, 19);

    assert(context.kind == CompletionContextKind::Unknown);

    std::cout << "All CompletionContext tests passed.\n";
    return 0;
}

