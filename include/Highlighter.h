#ifndef HIGHLIGHTER_H
#define HIGHLIGHTER_H

#include <set>
#include <string>
#include <vector>
#include "token.h"
#include "AST.h"

enum class Style {
    Plain, Keyword, Type, Variable, Function, Number, String, Operator, Comment, Invalid
};

class Highlighter {
private:
    struct Span {
        std::size_t offset;
        std::size_t length;
        Style style;
    };

    std::string source;
    std::vector<Span> spans;
    std::set<std::size_t> functionOffsets;

    void collectFunctions(const Node& node);
    Style styleFor(const Token& token) const;

    template <typename Wrap, typename Escape>
    std::string render(Wrap wrap, Escape escape) const;

public:
    Highlighter(const std::string& sourceCode, const std::vector<Token>& tokens, const Node* ast);

    std::string toANSI() const;
    std::string toHTML(const std::string& title = "B-Minor") const;
};

#endif
