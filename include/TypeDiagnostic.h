#ifndef TYPE_DIAGNOSTIC_H
#define TYPE_DIAGNOSTIC_H

#include <cstddef>
#include <string>

struct TypeDiagnostic {
    std::string message;
    std::string fileName;
    int line = 0;
    int column = 0;
    std::size_t length = 1;
};

#endif
