#include "TypeChecker.h"

#include <string>
#include <utility>

TypeChecker::TypeChecker(SymbolTypeLookup lookup)
    : symbolTypeLookup(std::move(lookup)) {}

void TypeChecker::report(const Node& node, const std::string& message) {
    diagnostics.push_back({
        DiagnosticSeverity::Error,
        "type error: " + message,
        node.fileName,
        node.line,
        node.column,
        node.length
    });
}

Type TypeChecker::typeFromSpec(const Node& node) const {
    if (node.text == "integer") return Type(TypeKind::Integer);
    if (node.text == "boolean") return Type(TypeKind::Boolean);
    if (node.text == "char") return Type(TypeKind::Char);
    if (node.text == "string") return Type(TypeKind::String);
    if (node.text == "void") return Type(TypeKind::Void);

    if (node.text == "array") {
        if (node.children.empty() || !node.children[0])
            return Type(TypeKind::Error);

        Type element = typeFromSpec(*node.children[0]);
        std::optional<std::size_t> size;

        if (node.children.size() > 1 && node.children[1]) {
            try {
                size = static_cast<std::size_t>(
                    std::stoull(node.children[1]->text)
                );
            } catch (...) {
                // A non-literal array size is not evaluated in this phase.
            }
        }

        return Type::makeArray(element, size);
    }

    if (node.text == "function") {
        if (node.children.empty() || !node.children[0])
            return Type(TypeKind::Error);

        Type result = typeFromSpec(*node.children[0]);
        std::vector<Type> parameters;

        for (std::size_t i = 1; i < node.children.size(); ++i) {
            if (node.children[i] &&
                node.children[i]->kind == NodeKind::Param &&
                !node.children[i]->children.empty() &&
                node.children[i]->children[0]) {
                parameters.push_back(
                    typeFromSpec(*node.children[i]->children[0])
                );
            }
        }

        return Type::makeFunction(result, parameters);
    }

    return Type(TypeKind::Error);
}

bool TypeChecker::isValidValueType(const Type& type) const {
    switch (type.kind) {
        case TypeKind::Void:
        case TypeKind::Error:
            return false;

        case TypeKind::Array:
            return type.elementType &&
                   isValidValueType(*type.elementType);

        case TypeKind::Function:
            if (!type.returnType) return false;

            if (type.returnType->kind != TypeKind::Void &&
                !isValidValueType(*type.returnType)) {
                return false;
            }

            for (const Type& parameter : type.parameterTypes) {
                if (!isValidValueType(parameter)) return false;
            }

            return true;

        default:
            return true;
    }
}

Type TypeChecker::checkExpression(Node& node) {
    Type result(TypeKind::Error);

    switch (node.kind) {
        case NodeKind::IntLiteral:
            result = Type(TypeKind::Integer);
            break;

        case NodeKind::BoolLiteral:
            result = Type(TypeKind::Boolean);
            break;

        case NodeKind::CharLiteral:
            result = Type(TypeKind::Char);
            break;

        case NodeKind::StringLiteral:
            result = Type(TypeKind::String);
            break;

        case NodeKind::Identifier:
            if (symbolTypeLookup) {
                std::optional<Type> found = symbolTypeLookup(node);
                if (found) {
                    result = *found;
                } else {
                    report(node, "Unable to resolve type of identifier '" +
                                 node.text + "'.");
                }
            } else {
                report(node, "Cannot resolve identifier '" + node.text +
                             "': no symbol lookup is available.");
            }
            break;

        case NodeKind::AssignExpr: {
            if (node.children.size() < 2 ||
                !node.children[0] || !node.children[1]) break;

            Type left = checkExpression(*node.children[0]);
            Type right = checkExpression(*node.children[1]);

            NodeKind leftKind = node.children[0]->kind;
            if (leftKind != NodeKind::Identifier &&
                leftKind != NodeKind::IndexExpr) {
                report(*node.children[0], "Left side of assignment is not assignable.");
            }

            if (!sameType(left, right)) {
                report(node, "Cannot assign value of type " +
                             typeToString(right) + " to " +
                             typeToString(left) + ".");
            }
            result = left;
            break;
        }

        case NodeKind::BinaryExpr: {
            if (node.children.size() < 2 ||
                !node.children[0] || !node.children[1]) break;

            Type left = checkExpression(*node.children[0]);
            Type right = checkExpression(*node.children[1]);
            const std::string& op = node.text;

            if (op == "+" || op == "-" || op == "*" ||
                op == "/" || op == "%" || op == "^") {
                if (left.kind != TypeKind::Error &&
                    right.kind != TypeKind::Error &&
                    (left.kind != TypeKind::Integer ||
                     right.kind != TypeKind::Integer)) {
                    report(node, "Operator '" + op +
                                 "' requires integer operands.");
                }
                result = Type(TypeKind::Integer);
            } else if (op == "<" || op == ">" ||
                       op == "<=" || op == ">=") {
                if (left.kind != TypeKind::Error &&
                    right.kind != TypeKind::Error &&
                    (left.kind != TypeKind::Integer ||
                     right.kind != TypeKind::Integer)) {
                    report(node, "Relational operator '" + op +
                                 "' requires integer operands.");
                }
                result = Type(TypeKind::Boolean);
            } else if (op == "==" || op == "!=") {
                const bool equalityComparable =
                    sameType(left, right) &&
                    (left.kind == TypeKind::Integer ||
                     left.kind == TypeKind::Boolean ||
                     left.kind == TypeKind::Char ||
                     left.kind == TypeKind::String);

                if (!equalityComparable &&
                    left.kind != TypeKind::Error &&
                    right.kind != TypeKind::Error) {
                    report(node, "Equality operands must have matching scalar types.");
                }
                result = Type(TypeKind::Boolean);
            } else if (op == "&&" || op == "||") {
                if (left.kind != TypeKind::Error &&
                    right.kind != TypeKind::Error &&
                    (left.kind != TypeKind::Boolean ||
                     right.kind != TypeKind::Boolean)) {
                    report(node, "Logical operator '" + op +
                                 "' requires boolean operands.");
                }
                result = Type(TypeKind::Boolean);
            }
            break;
        }

        case NodeKind::UnaryExpr: {
            if (node.children.empty() || !node.children[0]) break;
            Type operand = checkExpression(*node.children[0]);

            if (node.text == "-") {
                if (operand.kind != TypeKind::Integer &&
                    operand.kind != TypeKind::Error)
                    report(node, "Unary '-' requires an integer operand.");
                result = Type(TypeKind::Integer);
            } else if (node.text == "!") {
                if (operand.kind != TypeKind::Boolean &&
                    operand.kind != TypeKind::Error)
                    report(node, "Unary '!' requires a boolean operand.");
                result = Type(TypeKind::Boolean);
            }
            break;
        }

        case NodeKind::PostfixExpr: {
            if (node.children.empty() || !node.children[0]) break;
            Type operand = checkExpression(*node.children[0]);

            if (operand.kind != TypeKind::Integer &&
                operand.kind != TypeKind::Error)
                report(node, "Postfix increment/decrement requires an integer operand.");

            NodeKind operandKind = node.children[0]->kind;
            if (operandKind != NodeKind::Identifier &&
                operandKind != NodeKind::IndexExpr) {
                report(node, "Postfix operand is not assignable.");
            }
            result = Type(TypeKind::Integer);
            break;
        }

        case NodeKind::IndexExpr: {
            if (node.children.size() < 2 ||
                !node.children[0] || !node.children[1]) break;

            Type array = checkExpression(*node.children[0]);
            Type index = checkExpression(*node.children[1]);

            if (index.kind != TypeKind::Integer &&
                index.kind != TypeKind::Error)
                report(*node.children[1], "Array index must be an integer.");

            if (array.kind == TypeKind::Error) {
                result = Type(TypeKind::Error);
            } else if (array.kind != TypeKind::Array || !array.elementType) {
                report(*node.children[0], "Indexing requires an array.");
            } else {
                result = *array.elementType;
            }
            break;
        }

        case NodeKind::CallExpr: {
            if (node.children.empty() || !node.children[0]) break;

            Type callee = checkExpression(*node.children[0]);

            if (callee.kind != TypeKind::Function &&
                callee.kind != TypeKind::Error) {
                report(*node.children[0], "Called expression is not a function.");
                for (std::size_t i = 1; i < node.children.size(); ++i) {
                    if (node.children[i])
                        checkExpression(*node.children[i]);
                }
                break;
            }

            const std::size_t actualCount = node.children.size() - 1;
            const std::size_t expectedCount = callee.parameterTypes.size();

            if (callee.kind == TypeKind::Function && actualCount != expectedCount) {
                report(node, "Function expects " +
                             std::to_string(expectedCount) +
                             " argument(s), but " +
                             std::to_string(actualCount) + " provided.");
            }

            for (std::size_t i = 0; i < actualCount; ++i) {
                if (!node.children[i + 1]) continue;

                Type actual = checkExpression(*node.children[i + 1]);

                if (i < expectedCount &&
                    !sameType(actual, callee.parameterTypes[i])) {
                    report(*node.children[i + 1],
                           "Argument " + std::to_string(i + 1) +
                           " has type " + typeToString(actual) +
                           "; expected " +
                           typeToString(callee.parameterTypes[i]) + ".");
                }
            }

            if (callee.returnType) result = *callee.returnType;
            break;
        }

        case NodeKind::ArrayLiteral: {
            if (node.children.empty() || !node.children[0]) {
                report(node, "Cannot infer the type of an empty or malformed array literal.");
                break;
            }

            Type element = checkExpression(*node.children[0]);

            for (std::size_t i = 1; i < node.children.size(); ++i) {
                if (!node.children[i]) continue;

                Type current = checkExpression(*node.children[i]);
                if (!sameType(element, current)) {
                    report(*node.children[i],
                           "Array literal elements must have the same type.");
                }
            }

            result = Type::makeArray(element, node.children.size());
            break;
        }

        default:
            break;
    }

    node.inferredType = result;
    return result;
}

void TypeChecker::checkDeclaration(Node& node) {
    if (node.kind == NodeKind::VarDecl) {
        if (node.children.empty() || !node.children[0]) return;

        Type declared = typeFromSpec(*node.children[0]);

        if (!isValidValueType(declared)) {
            report(*node.children[0],
                   "Variable has an invalid value type: " +
                   typeToString(declared) + ".");
        }

        if (node.children.size() > 1 && node.children[1]) {
            Type actual = checkExpression(*node.children[1]);
            if (!sameType(declared, actual)) {
                report(*node.children[1],
                       "Initializer has type " + typeToString(actual) +
                       "; expected " + typeToString(declared) + ".");
            }
        }
        return;
    }

    if (node.kind == NodeKind::FuncDecl) {
        if (node.children.empty() || !node.children[0]) return;

        Type result = typeFromSpec(*node.children[0]);

        if (result.kind != TypeKind::Void &&
            !isValidValueType(result)) {
            report(*node.children[0],
                   "Function has an invalid return type: " +
                   typeToString(result) + ".");
        }

        std::optional<Type> previousReturn = currentReturnType;
        currentReturnType = result;

        for (std::size_t i = 1; i < node.children.size(); ++i) {
            if (!node.children[i]) continue;

            if (node.children[i]->kind == NodeKind::Param) {
                if (!node.children[i]->children.empty() &&
                    node.children[i]->children[0]) {
                    Type parameterType =
                        typeFromSpec(*node.children[i]->children[0]);

                    if (!isValidValueType(parameterType)) {
                        report(*node.children[i],
                               "Parameter has an invalid value type: " +
                               typeToString(parameterType) + ".");
                    }
                }
            } else if (node.children[i]->kind == NodeKind::Block) {
                checkStatement(*node.children[i]);

                if (result.kind != TypeKind::Void &&
                    !alwaysReturns(*node.children[i])) {
                    report(*node.children[i],
                           "Not all control-flow paths return a value.");
                }
            }
        }

        currentReturnType = previousReturn;
    }
}

bool TypeChecker::alwaysReturns(const Node& node) const {
    switch (node.kind) {
        case NodeKind::ReturnStmt:
            return true;

        case NodeKind::Block:
        case NodeKind::Program:
            for (const auto& child : node.children) {
                if (child && alwaysReturns(*child))
                    return true;
            }
            return false;

        case NodeKind::IfStmt:
            if (node.children.size() < 3 ||
                !node.children[1] ||
                !node.children[2]) {
                return false;
            }

            return alwaysReturns(*node.children[1]) &&
                   alwaysReturns(*node.children[2]);

        default:
            return false;
    }
}
void TypeChecker::checkStatement(Node& node) {
    switch (node.kind) {
        case NodeKind::Program:
        case NodeKind::Block:
            for (auto& child : node.children) {
                if (child) {
                    if (child->kind == NodeKind::VarDecl ||
                        child->kind == NodeKind::FuncDecl ||
                        child->kind == NodeKind::Param) {
                        checkDeclaration(*child);
                    } else {
                        checkStatement(*child);
                    }
                }
            }
            break;

        case NodeKind::VarDecl:
        case NodeKind::FuncDecl:
            checkDeclaration(node);
            break;

        case NodeKind::IfStmt:
        case NodeKind::WhileStmt: {
            if (node.children.empty() || !node.children[0]) break;

            Type condition = checkExpression(*node.children[0]);
            if (condition.kind != TypeKind::Boolean &&
                condition.kind != TypeKind::Error)
                report(*node.children[0], "Condition must have boolean type.");

            for (std::size_t i = 1; i < node.children.size(); ++i)
                if (node.children[i]) checkStatement(*node.children[i]);
            break;
        }

        case NodeKind::ForStmt:
            for (std::size_t i = 0; i < node.children.size(); ++i) {
                if (!node.children[i] ||
                    node.children[i]->kind == NodeKind::Empty) continue;

                if (i == 1) {
                    Type condition = checkExpression(*node.children[i]);
                    if (condition.kind != TypeKind::Boolean &&
                        condition.kind != TypeKind::Error)
                        report(*node.children[i],
                               "For-loop condition must have boolean type.");
                } else if (i == 3) {
                    checkStatement(*node.children[i]);
                } else {
                    checkExpression(*node.children[i]);
                }
            }
            break;

        case NodeKind::ReturnStmt:
            if (node.children.empty() || !node.children[0]) {
                if (currentReturnType &&
                    currentReturnType->kind != TypeKind::Void) {
                    report(node, "Non-void function must return a value.");
                }
            } else {
                Type actual = checkExpression(*node.children[0]);
                if (currentReturnType &&
                    !sameType(actual, *currentReturnType)) {
                    report(node, "Return type is " + typeToString(actual) +
                                 "; expected " +
                                 typeToString(*currentReturnType) + ".");
                }
                if (currentReturnType &&
                    currentReturnType->kind == TypeKind::Void) {
                    report(node, "Void function cannot return a value.");
                }
            }
            break;

        case NodeKind::PrintStmt:
            for (auto& child : node.children)
                if (child) checkExpression(*child);
            break;

        case NodeKind::ExprStmt:
            if (!node.children.empty() && node.children[0])
                checkExpression(*node.children[0]);
            break;

        case NodeKind::Empty:
            break;

        default:
            checkExpression(node);
            break;
    }
}

void TypeChecker::check(Node& program) {
    diagnostics.clear();
    currentReturnType.reset();
    checkStatement(program);
}










