#include "Highlighter.h"

using namespace std;

namespace {

const set<string> typeNames = {"integer", "boolean", "char", "string", "void", "array"};

const char* ansiCode(Style s) {
    switch (s) {
        case Style::Keyword:  return "\033[1;34m";
        case Style::Type:     return "\033[36m";
        case Style::Function: return "\033[33m";
        case Style::Number:   return "\033[38;5;208m";
        case Style::String:   return "\033[32m";
        case Style::Operator: return "\033[37m";
        case Style::Comment:  return "\033[2;3m";
        case Style::Invalid:  return "\033[4;31m";
        default:              return "";
    }
}

const char* htmlClass(Style s) {
    switch (s) {
        case Style::Keyword:  return "kw";
        case Style::Type:     return "type";
        case Style::Variable: return "var";
        case Style::Function: return "fn";
        case Style::Number:   return "lit";
        case Style::String:   return "str";
        case Style::Operator: return "op";
        case Style::Comment:  return "cmt";
        case Style::Invalid:  return "err";
        default:              return "";
    }
}

string escapeHtml(const string& text) {
    string out;
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;";  break;
            case '<': out += "&lt;";   break;
            case '>': out += "&gt;";   break;
            default:  out += c;
        }
    }
    return out;
}

const char* css = R"(
body   { background: #1e1e1e; margin: 0; padding: 1.5rem; }
pre    { font-family: Menlo, Consolas, "DejaVu Sans Mono", monospace;
         font-size: 14px; line-height: 1.5; color: #d4d4d4; margin: 0; }
.kw    { color: #569cd6; font-weight: bold; }
.type  { color: #4ec9b0; }
.var   { color: #ffffff; }
.fn    { color: #e5c07b; }
.lit   { color: #f0883e; }
.str   { color: #98c379; }
.op    { color: #b0b0b0; }
.cmt   { color: #7f848e; font-style: italic; }
.err   { color: #f44747; text-decoration: underline; }
)";

}

Highlighter::Highlighter(const string& sourceCode, const vector<Token>& tokens, const Node* ast)
    : source(sourceCode) {

    if (ast) collectFunctions(*ast);

    for (const Token& t : tokens) {
        if (t.type == TokenType::EndOfFile) continue;
        spans.push_back({t.offset, t.length, styleFor(t)});
    }
}

void Highlighter::collectFunctions(const Node& node) {
    if (node.kind == NodeKind::FuncDecl) {
        functionOffsets.insert(node.offset);
    }
    else if (node.kind == NodeKind::VarDecl && !node.children.empty() &&
             node.children[0]->kind == NodeKind::TypeSpec &&
             node.children[0]->text == "function") {
        functionOffsets.insert(node.offset);
    }
    else if (node.kind == NodeKind::CallExpr && !node.children.empty() &&
             node.children[0]->kind == NodeKind::Identifier) {
        functionOffsets.insert(node.children[0]->offset);
    }

    for (const auto& child : node.children) collectFunctions(*child);
}

Style Highlighter::styleFor(const Token& t) const {
    switch (t.type) {
        case TokenType::Keyword:
            return typeNames.count(t.lexeme) ? Style::Type : Style::Keyword;
        case TokenType::Identifier:
            return functionOffsets.count(t.offset) ? Style::Function : Style::Variable;
        case TokenType::IntegerLiteral:
        case TokenType::BooleanLiteral:
            return Style::Number;
        case TokenType::StringLiteral:
        case TokenType::CharacterLiteral:
            return Style::String;
        case TokenType::Operator:  return Style::Operator;
        case TokenType::Comment:   return Style::Comment;
        case TokenType::Invalid:   return Style::Invalid;
        default:                   return Style::Plain;
    }
}

template <typename Wrap, typename Escape>
string Highlighter::render(Wrap wrap, Escape escape) const {
    string out;
    size_t cursor = 0;

    for (const Span& s : spans) {
        if (s.offset < cursor) continue;
        out += escape(source.substr(cursor, s.offset - cursor));
        out += wrap(source.substr(s.offset, s.length), s.style);
        cursor = s.offset + s.length;
    }
    out += escape(source.substr(cursor));
    return out;
}

string Highlighter::toANSI() const {
    return render(
        [](const string& text, Style s) {
            string code = ansiCode(s);
            return code.empty() ? text : code + text + "\033[0m";
        },
        [](const string& text) { return text; });
}

string Highlighter::toHTML(const string& title) const {
    string body = render(
        [](const string& text, Style s) {
            string cls = htmlClass(s);
            string escaped = escapeHtml(text);
            return cls.empty() ? escaped : "<span class=\"" + cls + "\">" + escaped + "</span>";
        },
        [](const string& text) { return escapeHtml(text); });

    return "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n<title>" +
           escapeHtml(title) + "</title>\n<style>" + css + "</style>\n</head>\n<body>\n<pre>" +
           body + "</pre>\n</body>\n</html>\n";
}
