#ifndef SEMANTIC_DIAGNOSTIC_H
#define SEMANTIC_DIAGNOSTIC_H

#include <cstddef>
#include <string>

enum class DiagnosticSeverity {
    Error,
    Warning,
    Info
};

// One structured message produced by the semantic phase (severity, message,
// file, line, column and length of the faulty region, as required by the
// phase-2 specification).
struct SemanticDiagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string message;
    std::string fileName;
    int line = 0;
    int column = 0;
    std::size_t length = 1;

    std::string toString() const {
        std::string out;
        if (!fileName.empty()) out += fileName + ":";
        out += std::to_string(line) + ":" + std::to_string(column) + ": ";

        switch (severity) {
            case DiagnosticSeverity::Error:   out += "semantic error"; break;
            case DiagnosticSeverity::Warning: out += "warning";        break;
            case DiagnosticSeverity::Info:    out += "info";           break;
        }
        return out + ": " + message;
    }
};

#endif
