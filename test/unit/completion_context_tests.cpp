#include "CompletionContext.h"
#include "Lexer.h"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

static CompletionContext analyze(
    const std::string& source,
    int line,
    int column
) {
    Lexer lexer(source, "test.bminor");
    auto tokens = lexer.tokenize();

    CompletionContextAnalyzer analyzer(source, tokens);
    return analyzer.analyze(line, column);
}

int main() {
    {
        const std::string source = "integer counter = 10;";

        auto context = analyze(source, 1, 12);
        assert(context.kind == CompletionContextKind::Identifier);
        assert(context.prefix == "cou");
        assert(context.offset == 11);

        context = analyze(source, 1, 16);
        assert(context.kind == CompletionContextKind::Identifier);
        assert(context.prefix == "counter");

        context = analyze(source, 1, 19);
        assert(context.kind == CompletionContextKind::Unknown);
    }

    {
        const std::string source = "counter: ";

        auto context = analyze(source, 1, 10);
        assert(context.kind == CompletionContextKind::Type);
    }

    {
        const std::string source = "sum: function integer(x: ";

        auto context = analyze(source, 1, 26);
        assert(context.kind == CompletionContextKind::Type);
    }

    {
        const std::string source = "items: array [] ";

        auto context = analyze(source, 1, 17);
        assert(context.kind == CompletionContextKind::Type);
    }

    std::cout << "All CompletionContext tests passed.\n";
    return 0;
}
