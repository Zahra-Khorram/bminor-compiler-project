#include "CompletionContext.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace {

bool isScalarTypeKeyword(const Token& token) {
    if (token.type != TokenType::Keyword) return false;

    return token.lexeme == "integer" ||
           token.lexeme == "boolean" ||
           token.lexeme == "char" ||
           token.lexeme == "string" ||
           token.lexeme == "void";
}

bool isSuppressedToken(TokenType type) {
    return type == TokenType::Comment ||
           type == TokenType::StringLiteral ||
           type == TokenType::CharacterLiteral;
}

} // namespace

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

    // Do not suggest identifiers inside comments or literal contents. Those
    // tokens are atomic from the language parser's point of view.
    for (const Token& token : tokens) {
        if (isSuppressedToken(token.type) &&
            cursor >= token.offset &&
            cursor < token.offset + token.length) {
            context.kind = CompletionContextKind::Suppressed;
            return context;
        }
    }

    // Find a possibly incomplete identifier at the caret BEFORE analyzing
    // preceding syntax. This preserves the context in which a type prefix
    // (for example `int` after `value:`) is being written.
    const Token* prefixToken = nullptr;
    for (const Token& token : tokens) {
        if (token.type != TokenType::Identifier) continue;

        const std::size_t start = token.offset;
        const std::size_t end = start + token.length;
        if (cursor >= start && cursor <= end) {
            prefixToken = &token;
            context.prefix = token.lexeme.substr(
                0,
                std::min(cursor - start, token.length)
            );
            break;
        }
    }

    const std::size_t syntaxEnd = prefixToken ? prefixToken->offset : cursor;

    struct ParenthesisFrame {
        bool isCall = false;
        bool isForHeader = false;
        std::string functionName;
        std::size_t argumentIndex = 0;
    };

    std::vector<ParenthesisFrame> parentheses;

    bool expectingType = false;
    bool allowVoidType = false;
    bool allowArrayType = true;
    bool lastSemicolonInForHeader = false;

    const Token* previous = nullptr;
    const Token* priorToken = nullptr;

    for (const Token& token : tokens) {
        if (token.offset >= syntaxEnd) break;
        if (token.type == TokenType::Comment) continue;

        if (token.lexeme == "(") {
            ParenthesisFrame frame;
            frame.isForHeader =
                priorToken != nullptr && priorToken->lexeme == "for";
            frame.isCall =
                priorToken != nullptr &&
                priorToken->type == TokenType::Identifier;

            if (frame.isCall) frame.functionName = priorToken->lexeme;
            parentheses.push_back(std::move(frame));
        }
        else if (token.lexeme == ")") {
            if (!parentheses.empty()) parentheses.pop_back();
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
            allowVoidType = false;
            allowArrayType = true;
        }
        else if (expectingType && token.type == TokenType::Keyword &&
                 token.lexeme == "function") {
            // In B-Minor, `function` introduces a function declaration and
            // the following type is its return type.
            expectingType = true;
            allowVoidType = true;
            allowArrayType = true;
        }
        else if (expectingType && token.type == TokenType::Keyword &&
                 token.lexeme == "array") {
            expectingType = true;
            allowVoidType = false;
            allowArrayType = false;
        }
        else if (expectingType &&
                 (token.lexeme == "[" || token.lexeme == "]")) {
            expectingType = true;
            allowVoidType = false;
        }
        else if (expectingType && isScalarTypeKeyword(token)) {
            expectingType = false;
            allowVoidType = false;
            allowArrayType = true;
        }
        else if (expectingType) {
            // Any other token means the parser has left the type grammar.
            expectingType = false;
            allowVoidType = false;
            allowArrayType = true;
        }

        previous = &token;
        priorToken = &token;
    }

    if (expectingType) {
        context.kind = CompletionContextKind::Type;
        context.allowVoidType = allowVoidType;
        context.allowArrayType = allowArrayType;
        return context;
    }

    // Keep the nearest enclosing call. This is important for nested calls:
    // in `outer(a, inner(|))`, the expected type comes from inner's parameter.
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

    if (prefixToken != nullptr) {
        context.kind = CompletionContextKind::Identifier;
        return context;
    }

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

    if (last == "{" || last == "}" || last == ";" || last == "else") {
        context.kind = CompletionContextKind::StatementStart;
        return context;
    }

    return context;
}
