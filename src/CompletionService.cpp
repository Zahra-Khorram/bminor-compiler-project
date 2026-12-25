#include "CompletionService.h"

#include "Lexer.h"
#include "Parser.h"
#include "NameResolver.h"
#include "SymbolQuery.h"
#include "TypeUtils.h"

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

CompletionResult CompletionService::completeAt(
    const std::string& source,
    const std::string& fileName,
    int line,
    int column,
    std::size_t maxResults
) const {
    // Keep comments because SymbolQuery needs the complete token stream.
    Lexer lexer(source, fileName, true);
    std::vector<Token> tokens = lexer.tokenize();

    CompletionContextAnalyzer analyzer(source, tokens);

    CompletionResult result;
    result.context = analyzer.analyze(line, column);

    // Build the AST and resolve names before querying visible symbols.
    Parser parser(tokens);
    NodePtr ast = parser.parseProgram();

    if (!ast) {
        return result;
    }

    NameResolver resolver;
    resolver.resolve(*ast, fileName);

    SymbolQuery symbolQuery(resolver, source, tokens);

    std::vector<CompletionCandidate> candidates;

    const std::vector<CompletionCandidate> languageCandidates = {
          {"array", CompletionCandidateKind::Type, "array", "type"},
          {"boolean", CompletionCandidateKind::Type, "boolean", "type"},
          {"char", CompletionCandidateKind::Type, "char", "type"},
          {"integer", CompletionCandidateKind::Type, "integer", "type"},
          {"string", CompletionCandidateKind::Type, "string", "type"},
          {"void", CompletionCandidateKind::Type, "void", "type"},
          {"else", CompletionCandidateKind::Keyword, "", "keyword"},
          {"for", CompletionCandidateKind::Keyword, "", "keyword"},
          {"function", CompletionCandidateKind::Keyword, "", "keyword"},
          {"if", CompletionCandidateKind::Keyword, "", "keyword"},
          {"print", CompletionCandidateKind::Keyword, "", "keyword"},
          {"return", CompletionCandidateKind::Keyword, "", "keyword"},
          {"while", CompletionCandidateKind::Keyword, "", "keyword"},
          {"true", CompletionCandidateKind::Constant, "boolean", "constant"},
          {"false", CompletionCandidateKind::Constant, "boolean", "constant"}
      };

    // Determine the expected type from the enclosing function call.
    std::optional<Type> expectedType;

    if (!result.context.functionName.empty()) {
        for (const Symbol* symbol : symbolQuery.visibleSymbols(line, column)) {
            if (symbol == nullptr) continue;

            if (symbol->kind == SymbolKind::Function &&
                symbol->name == result.context.functionName &&
                symbol->type.kind == TypeKind::Function &&
                result.context.argumentIndex < symbol->type.parameterTypes.size()) {

                expectedType =
                    symbol->type.parameterTypes[result.context.argumentIndex];
                if (expectedType->kind == TypeKind::Error) {
                    expectedType.reset();
                }
                break;
            }
        }
    }

    for (const Symbol* symbol : symbolQuery.visibleSymbols(line, column)) {
        if (symbol == nullptr) continue;

        if (expectedType.has_value() &&
            (symbol->type.kind == TypeKind::Error ||
             !typeutil::typesEqual(symbol->type, *expectedType))) {
            continue;
        }

        CompletionCandidate candidate;
        candidate.name = symbol->name;

        switch (symbol->kind) {
            case SymbolKind::Variable:
            case SymbolKind::Parameter:
                candidate.kind = CompletionCandidateKind::Variable;
                break;

            case SymbolKind::Function:
                candidate.kind = CompletionCandidateKind::Function;
                break;
        }

        const SymbolInfo info = symbolQuery.describe(*symbol);
        candidate.typeName = info.type;
        candidate.detail = info.kind + " in " + info.scopeKind + " scope";

        candidates.push_back(std::move(candidate));
    }

    // Add language-level candidates. In a typed function argument, only
    // constants whose type matches the expected parameter are admissible.
    if (expectedType.has_value()) {
        for (const CompletionCandidate& candidate : languageCandidates) {
            if (candidate.kind == CompletionCandidateKind::Constant &&
                expectedType->kind == TypeKind::Boolean &&
                candidate.typeName == "boolean") {
                candidates.push_back(candidate);
            }
        }
    } else {
        for (const CompletionCandidate& candidate : languageCandidates) {
            if (result.context.kind == CompletionContextKind::Type) {
                if (candidate.kind != CompletionCandidateKind::Type) continue;
                if (candidate.name == "void" &&
                    !result.context.allowVoidType) continue;
                if (candidate.name == "array" &&
                    !result.context.allowArrayType) continue;
            }

            // `function` is a declaration introducer, not a value type or a
            // statement keyword inside a function body.
            if (result.context.kind == CompletionContextKind::StatementStart &&
                candidate.kind == CompletionCandidateKind::Keyword &&
                candidate.name == "function") {
                continue;
            }
            candidates.push_back(candidate);
        }
    }
    CompletionEngine engine;
    result.candidates = engine.complete(
        result.context,
        candidates,
        maxResults
    );

    return result;
}
