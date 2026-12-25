#include "CompletionContext.h"

#include <algorithm>
#include <cctype>

CompletionContextAnalyzer::CompletionContextAnalyzer(
    const std::string& sourceCode,
    const std::vector<Token>& tokenStream
)
    : source(sourceCode), tokens(tokenStream) {}

std::size_t CompletionContextAnalyzer::offsetOf(
    int line,
    int column
) const {
    if (line < 1 || column < 1) return source.size();

    int currentLine = 1;
    std::size_t lineStart = 0;

    while (currentLine < line && lineStart < source.size()) {
        if (source[lineStart] == '\n') {
            ++currentLine;
        }
        ++lineStart;
    }

    if (currentLine != line) return source.size();

    return std::min(
        lineStart + static_cast<std::size_t>(column - 1),
        source.size()
    );
}

CompletionContext CompletionContextAnalyzer::analyze(
    int line,
    int column
) const {
    CompletionContext context;
    context.offset = offsetOf(line, column);

    const std::size_t cursor = context.offset;

    for (const Token& token : tokens) {
        if (token.type != TokenType::Identifier) continue;

        const std::size_t start = token.offset;
        const std::size_t end = start + token.length;

        if (cursor >= start && cursor <= end) {
            context.kind = CompletionContextKind::Identifier;

            const std::size_t prefixLength =
                std::min(cursor - start, token.length);

            context.prefix = token.lexeme.substr(0, prefixLength);
            return context;
        }
    }

    return context;
}
