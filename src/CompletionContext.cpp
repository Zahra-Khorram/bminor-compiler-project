#include "CompletionContext.h"

#include <algorithm>

static bool isTypeKeyword(const Token& token) {
    if (token.type != TokenType::Keyword) return false;

    return token.lexeme == "integer" ||
           token.lexeme == "boolean" ||
           token.lexeme == "char" ||
           token.lexeme == "string" ||
           token.lexeme == "void" ||
           token.lexeme == "array" ||
           token.lexeme == "function";
}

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

    bool expectingType = false;
    const Token* previous = nullptr;
    const Token* priorToken = nullptr;
    std::vector<bool> parenForHeader;
    bool lastSemicolonInForHeader = false;

    for (const Token& token : tokens) {
        if (token.offset >= cursor) break;
        if (token.type == TokenType::Comment) continue;

        if (token.lexeme == "(") {
            parenForHeader.push_back(
                priorToken != nullptr && priorToken->lexeme == "for"
            );
        } else if (token.lexeme == ")" && !parenForHeader.empty()) {
            parenForHeader.pop_back();
        }

        lastSemicolonInForHeader =
            token.lexeme == ";" &&
            std::find(parenForHeader.begin(), parenForHeader.end(), true)
                != parenForHeader.end();

        if (token.lexeme == ":") {
            expectingType = true;
        } else if (token.lexeme == "function" &&
                   token.type == TokenType::Keyword) {
            expectingType = true;
        } else if (expectingType &&
                   (token.lexeme == "[" || token.lexeme == "]" ||
                    token.lexeme == "array")) {
            expectingType = true;
        } else if (expectingType && isTypeKeyword(token)) {
            if (token.lexeme != "array" &&
                token.lexeme != "function") {
                expectingType = false;
            }
        } else if (expectingType) {
            expectingType = false;
        }

        previous = &token;
        priorToken = &token;
    }

    if (expectingType) {
        context.kind = CompletionContextKind::Type;
        return context;
    }

    for (const Token& token : tokens) {
        if (token.type != TokenType::Identifier) continue;

        const std::size_t start = token.offset;
        const std::size_t end = start + token.length;

        if (cursor >= start && cursor <= end) {
            context.kind = CompletionContextKind::Identifier;
            context.prefix = token.lexeme.substr(
                0, std::min(cursor - start, token.length)
            );
            return context;
        }
    }

    if (previous == nullptr) return context;

    const std::string& last = previous->lexeme;

    if (last == "=" || last == "+" || last == "-" ||
        last == "*" || last == "/" || last == "%" ||
        last == "^" || last == "!" || last == "==" ||
        last == "!=" || last == "<" || last == "<=" ||
        last == ">" || last == ">=" || last == "&&" ||
        last == "||" || last == "(" || last == "[" ||
        last == ",") {
        context.kind = CompletionContextKind::ExpressionStart;
        return context;
    }

    if (last == "return" || last == "print") {
        context.kind = CompletionContextKind::ExpressionStart;
        return context;
    }

    if (last == ";" && lastSemicolonInForHeader) {
        context.kind = CompletionContextKind::ExpressionStart;
        return context;
    }
    if (last == "{" || last == ";" || last == "else") {
        context.kind = CompletionContextKind::StatementStart;
        return context;
    }

    return context;
}


