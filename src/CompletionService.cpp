#include "CompletionService.h"

#include "Lexer.h"

CompletionResult CompletionService::completeAt(
    const std::string& source,
    const std::string& fileName,
    int line,
    int column,
    const std::vector<CompletionCandidate>& candidates,
    std::size_t maxResults
) const {
    Lexer lexer(source, fileName);
    std::vector<Token> tokens = lexer.tokenize();

    CompletionContextAnalyzer analyzer(source, tokens);

    CompletionResult result;
    result.context = analyzer.analyze(line, column);

    CompletionEngine engine;
    result.candidates = engine.complete(
        result.context,
        candidates,
        maxResults
    );

    return result;
}
