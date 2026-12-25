#ifndef COMPLETION_ENGINE_H
#define COMPLETION_ENGINE_H

#include "CompletionContext.h"
#include <cstddef>
#include <string>
#include <vector>

enum class CompletionCandidateKind {
    Variable,
    Function,
    Type,
    Keyword,
    Constant
};

struct CompletionCandidate {
    std::string name;
    CompletionCandidateKind kind = CompletionCandidateKind::Variable;
    std::string typeName;
    std::string detail;
};

class CompletionEngine {
public:
    std::vector<CompletionCandidate> complete(
        const CompletionContext& context,
        const std::vector<CompletionCandidate>& candidates,
        std::size_t maxResults = 20
    ) const;

private:
    bool isAllowed(
        CompletionContextKind context,
        CompletionCandidateKind candidate
    ) const;

    bool matchesPrefix(
        const std::string& name,
        const std::string& prefix
    ) const;
};

#endif
