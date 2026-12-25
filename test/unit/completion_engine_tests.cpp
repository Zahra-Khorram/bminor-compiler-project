#include "CompletionEngine.h"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

static CompletionCandidate candidate(
    const std::string& name,
    CompletionCandidateKind kind,
    const std::string& typeName = "",
    const std::string& detail = ""
) {
    return {name, kind, typeName, detail};
}

int main() {
    CompletionEngine engine;

    const std::vector<CompletionCandidate> candidates = {
        candidate("count", CompletionCandidateKind::Variable, "integer"),
        candidate("counter", CompletionCandidateKind::Variable, "integer"),
        candidate("calculate", CompletionCandidateKind::Function, "integer"),
        candidate("integer", CompletionCandidateKind::Type),
        candidate("boolean", CompletionCandidateKind::Type),
        candidate("if", CompletionCandidateKind::Keyword),
        candidate("return", CompletionCandidateKind::Keyword),
        candidate("true", CompletionCandidateKind::Constant, "boolean"),
        candidate("false", CompletionCandidateKind::Constant, "boolean")
    };

    {
        CompletionContext context;
        context.kind = CompletionContextKind::ExpressionStart;
        context.prefix = "cou";
        auto results = engine.complete(context, candidates);
        assert(results.size() == 2);
        assert(results[0].name == "count");
        assert(results[1].name == "counter");
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::Type;
        auto results = engine.complete(context, candidates);
        assert(results.size() == 2);
        for (const auto& result : results)
            assert(result.kind == CompletionCandidateKind::Type);
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::StatementStart;
        auto results = engine.complete(context, candidates);
        assert(results.size() == 3);
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::FunctionArgument;
        context.functionName = "calculate";
        context.argumentIndex = 0;
        auto results = engine.complete(context, candidates);
        assert(results.size() == 7);
        for (const auto& result : results)
            assert(result.kind != CompletionCandidateKind::Type);
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::Identifier;
        context.prefix = "count";
        auto results = engine.complete(context, candidates);
        assert(results.size() == 2);
        assert(results[0].name == "count");
        assert(results[1].name == "counter");
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::Unknown;
        auto results = engine.complete(context, candidates, 3);
        assert(results.size() == 3);
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::Unknown;
        auto results = engine.complete(context, candidates, 0);
        assert(results.empty());
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::ExpressionStart;
        context.prefix = "xyz";
        auto results = engine.complete(context, candidates);
        assert(results.empty());
    }

    {
        CompletionContext context;
        context.kind = CompletionContextKind::Unknown;
        auto input = candidates;
        input.push_back(candidate("", CompletionCandidateKind::Variable));
        auto results = engine.complete(context, input);
        assert(results.size() == candidates.size());
    }

    std::cout << "All CompletionEngine tests passed.\n";
    return 0;
}
