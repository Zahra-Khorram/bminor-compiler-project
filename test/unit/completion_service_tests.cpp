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
    // Expected-type completion for function arguments.
    {
        const std::string source = R"(takes: function void (x: integer, y: boolean) = {}
main: function void () = {
    first: integer = 1;
    second: integer = 2;
    flag: boolean = true;
    takes(first, flag);
}
)";

        auto positionOf = [&](std::size_t offset) {
            int line = 1;
            int column = 1;

            for (std::size_t i = 0; i < offset; ++i) {
                if (source[i] == '\n') {
                    ++line;
                    column = 1;
                } else {
                    ++column;
                }
            }

            return std::pair<int, int>{line, column};
        };

        const std::size_t callPosition = source.find("first, flag");
        assert(callPosition != std::string::npos);

        // First argument: integer is expected.
        {
            auto [line, column] = positionOf(callPosition);

            CompletionResult result =
                service.completeAt(source, "test.bminor", line, column);

            assert(result.context.functionName == "takes");
            assert(result.context.argumentIndex == 0);

            assert(!result.candidates.empty());

            for (const auto& candidate : result.candidates) {
                assert(candidate.typeName == "integer");
            }

            bool foundFirst = false;
            bool foundSecond = false;

            for (const auto& candidate : result.candidates) {
                if (candidate.name == "first") foundFirst = true;
                if (candidate.name == "second") foundSecond = true;
            }

            assert(foundFirst);
            assert(foundSecond);
        }

        // Second argument: boolean is expected.
        {
            auto [line, column] = positionOf(callPosition + 7);

            CompletionResult result =
                service.completeAt(source, "test.bminor", line, column);

            assert(result.context.functionName == "takes");
            assert(result.context.argumentIndex == 1);

            assert(!result.candidates.empty());

            for (const auto& candidate : result.candidates) {
                assert(candidate.typeName == "boolean");
            }

            assert(result.candidates.size() == 3);
            bool foundFlag = false;
            bool foundTrue = false;
            bool foundFalse = false;
            for (const auto& candidate : result.candidates) {
                assert(candidate.typeName == "boolean");
                if (candidate.name == "flag") foundFlag = true;
                if (candidate.name == "true") foundTrue = true;
                if (candidate.name == "false") foundFalse = true;
            }
            assert(foundFlag && foundTrue && foundFalse);
        }
    }
    // Statement-start completion must include visible variables and functions,
    // in addition to statement keywords.
    {
        const std::string source = R"(main: function void (input: integer) = {
    localValue: integer = 1;

}
)";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 3, 1
        );
        assert(result.context.kind == CompletionContextKind::StatementStart);
        bool foundLocal = false;
        bool foundParameter = false;
        bool foundFunction = false;
        bool foundPrint = false;
        bool foundInvalidFunctionKeyword = false;
        for (const auto& candidate : result.candidates) {
            if (candidate.name == "localValue" &&
                candidate.kind == CompletionCandidateKind::Variable) foundLocal = true;
            if (candidate.name == "input" &&
                candidate.kind == CompletionCandidateKind::Variable &&
                candidate.typeName == "integer") foundParameter = true;
            if (candidate.name == "main" &&
                candidate.kind == CompletionCandidateKind::Function) foundFunction = true;
            if (candidate.name == "print" &&
                candidate.kind == CompletionCandidateKind::Keyword) foundPrint = true;
            if (candidate.name == "function" &&
                candidate.kind == CompletionCandidateKind::Keyword) foundInvalidFunctionKeyword = true;
        }
        assert(foundLocal && foundParameter && foundFunction && foundPrint);
        assert(!foundInvalidFunctionKeyword);
    }

    // Type positions provide the built-in B-Minor types.
    {
        const std::string source = R"(main: function void () = {
    value:
}
)";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 2, 11
        );
        assert(result.context.kind == CompletionContextKind::Type);
        bool foundInteger = false;
        bool foundBoolean = false;
        bool foundChar = false;
        bool foundString = false;
        bool foundArray = false;
        bool foundVoid = false;
        bool foundFunctionAsType = false;
        for (const auto& candidate : result.candidates) {
            if (candidate.name == "integer") foundInteger = true;
            if (candidate.name == "boolean") foundBoolean = true;
            if (candidate.name == "char") foundChar = true;
            if (candidate.name == "string") foundString = true;
            if (candidate.name == "array") foundArray = true;
            if (candidate.name == "void") foundVoid = true;
            if (candidate.name == "function" &&
                candidate.kind == CompletionCandidateKind::Type) foundFunctionAsType = true;
        }
        assert(foundInteger && foundBoolean && foundChar && foundString && foundArray);
        assert(!foundVoid && !foundFunctionAsType);
    }


    // A partially typed type is filtered by its prefix, not treated as an
    // ordinary identifier. `void` is only offered for a function return type.
    {
        const std::string source = R"(main: function integer () = {
    value: int
}
)";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 2, 15
        );
        assert(result.context.kind == CompletionContextKind::Type);
        assert(result.context.prefix == "int");
        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "integer");
    }
    {
        const std::string source = "noop: function vo";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 1, 18
        );
        assert(result.context.kind == CompletionContextKind::Type);
        assert(result.context.allowVoidType);
        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "void");
    }
    {
        const std::string source = R"(main: function integer () = {
    value: vo
}
)";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 2, 13
        );
        assert(result.context.kind == CompletionContextKind::Type);
        assert(!result.context.allowVoidType);
        assert(result.candidates.empty());
    }

    // The array constructor is not offered again when the element type is
    // expected after `array []`.
    {
        const std::string source = R"(main: function integer () = {
    values: array [] int
}
)";
        CompletionResult result = service.completeAt(
            source, "test.bminor", 2, 25
        );
        assert(result.context.kind == CompletionContextKind::Type);
        for (const auto& candidate : result.candidates) {
            assert(candidate.name != "array");
        }
        assert(result.candidates.size() == 1);
        assert(result.candidates[0].name == "integer");
    }

    // Completion is disabled in comments and strings instead of suggesting
    // language keywords or visible symbols in non-code text.
    {
        const std::string source = R"(main: function integer () = {
    // pri
    print "pri";
    return 0;
}
)";
        CompletionResult inComment = service.completeAt(
            source, "test.bminor", 2, 9
        );
        assert(inComment.context.kind == CompletionContextKind::Suppressed);
        assert(inComment.candidates.empty());

        CompletionResult inString = service.completeAt(
            source, "test.bminor", 3, 12
        );
        assert(inString.context.kind == CompletionContextKind::Suppressed);
        assert(inString.candidates.empty());
    }

    // A symbol from a nested block is visible inside it but not after the
    // closing brace. Outer and function-local variables remain visible.
    {
        const std::string source = R"(globalValue: integer = 1;
main: function integer () = {
    localValue: integer = 2;
    {
        innerValue: integer = 3;
        innerValue;
    }

    return 0;
}
)";
        CompletionResult afterBlock = service.completeAt(
            source, "test.bminor", 8, 5
        );
        assert(afterBlock.context.kind == CompletionContextKind::StatementStart);
        bool foundGlobal = false;
        bool foundLocal = false;
        bool foundInner = false;
        for (const auto& candidate : afterBlock.candidates) {
            foundGlobal |= candidate.name == "globalValue";
            foundLocal |= candidate.name == "localValue";
            foundInner |= candidate.name == "innerValue";
        }
        assert(foundGlobal && foundLocal);
        assert(!foundInner);
    }

    std::cout << "All CompletionService tests passed.\n";
    return 0;
}
