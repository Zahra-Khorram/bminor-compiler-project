#include "CompletionService.h"

#include <cassert>
#include <iostream>
#include <vector>

int main() {
    CompletionService service;

    const std::vector<CompletionCandidate> candidates = {
        {"count", CompletionCandidateKind::Variable, "integer", "A variable"},
        {"counter", CompletionCandidateKind::Variable, "integer", "A counter"},
        {"calculate", CompletionCandidateKind::Function, "integer", "A function"},
        {"boolean", CompletionCandidateKind::Type, "", "Boolean type"}
    };

    {
        const std::string source = "cou";

        CompletionResult result = service.completeAt(
            source, "test.bminor", 1, 4, candidates
        );

        assert(result.context.kind == CompletionContextKind::Identifier);
        assert(result.context.prefix == "cou");
        assert(result.candidates.size() == 2);
        assert(result.candidates[0].name == "count");
        assert(result.candidates[1].name == "counter");
    }

    {
        const std::string source = "cou";

        CompletionResult result = service.completeAt(
            source, "test.bminor", 1, 4, candidates, 1
        );

        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "count");
    }

    {
        const std::string source = "cou";

        CompletionResult result = service.completeAt(
            source, "test.bminor", 1, 4, candidates, 0
        );

        assert(result.candidates.empty());
    }

    std::cout << "All CompletionService tests passed.\n";
    return 0;
}
