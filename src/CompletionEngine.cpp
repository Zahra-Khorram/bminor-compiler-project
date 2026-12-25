#include "CompletionEngine.h"
#include <algorithm>
#include <cctype>

bool CompletionEngine::isAllowed(
    CompletionContextKind context,
    CompletionCandidateKind candidate
) const {
    switch (context) {
        case CompletionContextKind::Type:
            return candidate == CompletionCandidateKind::Type;

        case CompletionContextKind::StatementStart:
            // An identifier-led statement may be either a variable assignment
            // or a function call, so visible variables belong here as well.
            return candidate == CompletionCandidateKind::Variable ||
                   candidate == CompletionCandidateKind::Function ||
                   candidate == CompletionCandidateKind::Keyword;

        case CompletionContextKind::ExpressionStart:
            return candidate == CompletionCandidateKind::Variable ||
                   candidate == CompletionCandidateKind::Function ||
                   candidate == CompletionCandidateKind::Constant;

        case CompletionContextKind::Identifier:
            // Partial keywords such as `pri` -> `print` are useful while
            // editing an identifier-like token at any syntactic position.
            return candidate == CompletionCandidateKind::Variable ||
                   candidate == CompletionCandidateKind::Function ||
                   candidate == CompletionCandidateKind::Constant ||
                   candidate == CompletionCandidateKind::Keyword;

        case CompletionContextKind::FunctionArgument:
            return candidate == CompletionCandidateKind::Variable ||
                   candidate == CompletionCandidateKind::Function ||
                   candidate == CompletionCandidateKind::Constant;

        case CompletionContextKind::Suppressed:
            return false;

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
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(name[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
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
            const auto rank = [&context](const std::string& name) {
                if (name == context.prefix) return 0; // exact, case-sensitive

                const auto equalsIgnoreCase = [](const std::string& a,
                                                 const std::string& b) {
                    if (a.size() != b.size()) return false;
                    for (std::size_t i = 0; i < a.size(); ++i) {
                        if (std::tolower(static_cast<unsigned char>(a[i])) !=
                            std::tolower(static_cast<unsigned char>(b[i]))) {
                            return false;
                        }
                    }
                    return true;
                };
                if (equalsIgnoreCase(name, context.prefix)) return 1;

                bool caseSensitivePrefix = name.size() >= context.prefix.size();
                for (std::size_t i = 0; caseSensitivePrefix &&
                                        i < context.prefix.size(); ++i) {
                    caseSensitivePrefix = name[i] == context.prefix[i];
                }
                return caseSensitivePrefix ? 2 : 3;
            };

            // Stable sorting preserves the innermost-scope-first order for
            // candidates with the same prefix-match quality.
            return rank(left.name) < rank(right.name);
        }
    );

    if (results.size() > maxResults) {
        results.resize(maxResults);
    }

    return results;
}
