#include "CompletionEngine.h"
#include <algorithm>

bool CompletionEngine::isAllowed(
    CompletionContextKind context,
    CompletionCandidateKind candidate
) const {
    switch (context) {
        case CompletionContextKind::Type:
            return candidate == CompletionCandidateKind::Type;

        case CompletionContextKind::StatementStart:
            return candidate == CompletionCandidateKind::Keyword ||
                   candidate == CompletionCandidateKind::Function;

        case CompletionContextKind::ExpressionStart:
        case CompletionContextKind::Identifier:
        case CompletionContextKind::FunctionArgument:
            return candidate == CompletionCandidateKind::Variable ||
                   candidate == CompletionCandidateKind::Function ||
                   candidate == CompletionCandidateKind::Constant ||
                   candidate == CompletionCandidateKind::Keyword;

        case CompletionContextKind::Unknown:
            return true;
    }

    return false;
}

bool CompletionEngine::matchesPrefix(
    const std::string& name,
    const std::string& prefix
) const {
    if (prefix.size() > name.size()) return false;
    return name.compare(0, prefix.size(), prefix) == 0;
}

std::vector<CompletionCandidate> CompletionEngine::complete(
    const CompletionContext& context,
    const std::vector<CompletionCandidate>& candidates,
    std::size_t maxResults
) const {
    std::vector<CompletionCandidate> results;

    if (maxResults == 0) return results;

    for (const auto& candidate : candidates) {
        if (candidate.name.empty()) continue;
        if (!isAllowed(context.kind, candidate.kind)) continue;
        if (!matchesPrefix(candidate.name, context.prefix)) continue;

        results.push_back(candidate);
    }

    std::stable_sort(
        results.begin(),
        results.end(),
        [&context](const auto& left, const auto& right) {
            return left.name == context.prefix &&
                   right.name != context.prefix;
        }
    );

    if (results.size() > maxResults) {
        results.resize(maxResults);
    }

    return results;
}
