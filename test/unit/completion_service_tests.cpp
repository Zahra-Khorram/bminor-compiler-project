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

    // Semantic completion: a local variable should be suggested.
    {
        const std::string source = R"(globalValue: integer = 1;
main: function void () = {
    localValue: integer = 2;
    loc
}
)";

        CompletionResult result = service.completeAt(
            source, "test.bminor", 4, 8
        );

        assert(result.context.kind == CompletionContextKind::Identifier);
        assert(result.context.prefix == "loc");
        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "localValue");
        assert(result.candidates[0].typeName == "integer");
    }

    // Semantic completion must respect block scope boundaries.
    {
        const std::string source = R"(main: function void () = {
    local: integer = 1;
    {
        inner: integer = 2;
        inn
    }
    inn
}
)";

        CompletionResult inside = service.completeAt(
            source, "test.bminor", 5, 12
        );

        assert(inside.candidates.size() == 1);
        assert(inside.candidates[0].name == "inner");

        CompletionResult outside = service.completeAt(
            source, "test.bminor", 7, 8
        );

        assert(outside.candidates.empty());
    }

    // Semantic completion must respect shadowing.
    {
        const std::string source = R"(value: integer = 1;
main: function void () = {
    value: boolean = true;
    val
}
)";

        CompletionResult result = service.completeAt(
            source, "test.bminor", 4, 8
        );

        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "value");
        assert(result.candidates[0].typeName == "boolean");
    }
    std::cout << "All CompletionService tests passed.\n";
    return 0;
}
