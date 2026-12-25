#ifndef COMPLETION_SERVICE_H
#define COMPLETION_SERVICE_H

#include "CompletionContext.h"
#include "CompletionEngine.h"

#include <cstddef>
#include <string>
#include <vector>

struct CompletionResult {
    CompletionContext context;
    std::vector<CompletionCandidate> candidates;
};

class CompletionService {
public:
    // Existing API: completion from an externally supplied candidate list.
    CompletionResult completeAt(
        const std::string& source,
        const std::string& fileName,
        int line,
        int column,
        const std::vector<CompletionCandidate>& candidates,
        std::size_t maxResults = 20
    ) const;

    // Semantic API: completion from symbols visible at the caret.
    CompletionResult completeAt(
        const std::string& source,
        const std::string& fileName,
        int line,
        int column,
        std::size_t maxResults = 20
    ) const;
};

#endif
