
#ifndef AST_H
#define AST_H

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Type.h"



enum class NodeKind {
    Program, VarDecl, FuncDecl, Param, TypeSpec,
    Block, IfStmt, WhileStmt, ForStmt, ReturnStmt, PrintStmt, ExprStmt, Empty,
    AssignExpr, BinaryExpr, UnaryExpr, PostfixExpr, CallExpr, IndexExpr, ArrayLiteral,
    Identifier, IntLiteral, BoolLiteral, StringLiteral, CharLiteral,
    Error
};

const char* nodeKindName(NodeKind kind);

struct Symbol;

struct Node;
using NodePtr = std::unique_ptr<Node>;

struct Node {
    NodeKind kind;
    std::string text;

    // Source location
    std::string fileName;
    int line;
    int column;
    std::size_t offset;
    std::size_t length;

    // Semantic information
    std::string type;
    std::optional<Type> inferredType;
    Symbol* resolvedSymbol = nullptr;

    std::vector<NodePtr> children;

    Node(
        NodeKind k,
        std::string t,
        int l,
        int c,
        std::size_t o,
        std::string file = "",
        std::size_t len = 0
    )
        : kind(k),
          text(std::move(t)),
          fileName(std::move(file)),
          line(l),
          column(c),
          offset(o),
          length(len) {}

    void add(NodePtr child) {
        if (child) {
            children.push_back(std::move(child));
        }
    }

    bool isLeaf() const {
        return children.empty();
    }
};

void printAST(const Node& node, std::ostream& os, int indent = 0);

#endif
