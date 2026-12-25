#include "CompletionContext.h"

#include <algorithm>
#include <vector>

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
) : source(sourceCode), tokens(tokenStream) {}

std::size_t CompletionContextAnalyzer::offsetOf(
    int line,
    int column
) const {
    if (line < 1 || column < 1) return source.size();

    int currentLine = 1;
    std::size_t lineStart = 0;

    while (currentLine < line && lineStart < source.size()) {
        if (source[lineStart] == '\n') ++currentLine;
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

    struct ParenthesisFrame {
        bool isCall = false;
        bool isForHeader = false;
        std::string functionName;
        std::size_t argumentIndex = 0;
    };

    std::vector<ParenthesisFrame> parentheses;

    bool expectingType = false;
    bool lastSemicolonInForHeader = false;

    const Token* previous = nullptr;
    const Token* priorToken = nullptr;

    for (const Token& token : tokens) {
        if (token.offset >= cursor) break;
        if (token.type == TokenType::Comment) continue;

        if (token.lexeme == "(") {
            ParenthesisFrame frame;

            frame.isForHeader =
                priorToken != nullptr &&
                priorToken->lexeme == "for";

            frame.isCall =
                priorToken != nullptr &&
                priorToken->type == TokenType::Identifier;

            if (frame.isCall) {
                frame.functionName = priorToken->lexeme;
            }

            parentheses.push_back(frame);
        }
        else if (token.lexeme == ")") {
            if (!parentheses.empty()) {
                parentheses.pop_back();
            }
        }
        else if (token.lexeme == ",") {
            if (!parentheses.empty() && parentheses.back().isCall) {
                ++parentheses.back().argumentIndex;
            }
        }

        lastSemicolonInForHeader =
            token.lexeme == ";" &&
            std::any_of(
                parentheses.begin(),
                parentheses.end(),
                [](const ParenthesisFrame& frame) {
                    return frame.isForHeader;
                }
            );

        if (token.lexeme == ":") {
            expectingType = true;
        }
        else if (token.lexeme == "function" &&
                 token.type == TokenType::Keyword) {
            expectingType = true;
        }
        else if (expectingType &&
                 (token.lexeme == "[" ||
                  token.lexeme == "]" ||
                  token.lexeme == "array")) {
            expectingType = true;
        }
        else if (expectingType && isTypeKeyword(token)) {
            if (token.lexeme != "array" &&
                token.lexeme != "function") {
                expectingType = false;
            }
        }
        else if (expectingType) {
            expectingType = false;
        }

        previous = &token;
        priorToken = &token;
    }

    if (expectingType) {
        context.kind = CompletionContextKind::Type;
        return context;
    }

    // Preserve enclosing function-call information.
    const ParenthesisFrame* enclosingCall = nullptr;
    for (auto frame = parentheses.rbegin(); frame != parentheses.rend(); ++frame) {
        if (frame->isCall) {
            enclosingCall = &*frame;
            break;
        }
    }
    const bool insideFunctionCall = enclosingCall != nullptr;

    if (insideFunctionCall) {
        context.functionName = enclosingCall->functionName;
        context.argumentIndex = enclosingCall->argumentIndex;
    }

    // Detect an identifier prefix under the cursor.
    for (const Token& token : tokens) {
        if (token.type != TokenType::Identifier) continue;

        const std::size_t start = token.offset;
        const std::size_t end = start + token.length;

        if (cursor >= start && cursor <= end) {
            context.kind = CompletionContextKind::Identifier;
            context.prefix = token.lexeme.substr(
                0,
                std::min(cursor - start, token.length)
            );
            return context;
        }
    }

    // Detect the current function argument.
    if (insideFunctionCall) {
        context.kind = CompletionContextKind::FunctionArgument;
        return context;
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

