#ifndef COMPLETION_CONTEXT_H
#define COMPLETION_CONTEXT_H

#include "token.h"

#include <cstddef>
#include <string>
#include <vector>

enum class CompletionContextKind {
    Unknown,
    ExpressionStart,
    StatementStart,
    Identifier,
    Type,
    FunctionArgument,
    Suppressed
};

struct CompletionContext {
    CompletionContextKind kind = CompletionContextKind::Unknown;

    // Identifier prefix currently being typed.
    std::string prefix;

    // Function call information, when inside an argument list.
    std::string functionName;
    std::size_t argumentIndex = 0;

    // Source position (zero-based offset).
    std::size_t offset = 0;

    // Type completion is context-sensitive: void is only valid as a
    // function return type, and array is only suggested before its [] part.
    bool allowVoidType = false;
    bool allowArrayType = true;
};

class CompletionContextAnalyzer {
private:
    std::string source;
    std::vector<Token> tokens;

    std::size_t offsetOf(int line, int column) const;

public:
    CompletionContextAnalyzer(
        const std::string& sourceCode,
        const std::vector<Token>& tokenStream
    );

    CompletionContext analyze(int line, int column) const;
};

#endif
