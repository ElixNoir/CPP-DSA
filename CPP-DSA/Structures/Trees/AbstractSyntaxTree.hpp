#pragma once

#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

using NodeId   = uint32_t;
using SymbolId = uint32_t;

enum class BinaryOp : uint8_t {

    Add, Sub, Mul, Div,
    Eq, Neq, Lt, Le, Gt, Ge,
    LogicalAnd, LogicalOr

};

enum class UnaryOp : uint8_t {

    Negate,
    Plus,
    LogicalNot

};

// 1. String Interner
class StringInterner {
    struct StringHash {
        using is_transparent = void;
        size_t operator()(std::string_view sv) const { return std::hash<std::string_view>{}(sv); }
    };

    std::unordered_map<std::string, SymbolId, StringHash, std::equal_to<>> to_id_;
    std::vector<std::string> names_;

public:
    SymbolId intern(std::string_view name) {
        if (auto it = to_id_.find(name); it != to_id_.end()) return it->second;
        auto id = static_cast<SymbolId>(names_.size());
        names_.emplace_back(name);
        to_id_.emplace(names_.back(), id);
        return id;
    }

    std::string_view resolve(SymbolId id) const { return names_.at(id); }
    size_t size() const { return names_.size(); }
};

// 2. Symbol Metadata for `const` enforcement and constant propagation
struct SymbolInfo {
    bool is_const = false;
    bool is_declared = false;
    bool has_const_value = false;
    double const_value = 0.0;
};

// 3. Compact AST Nodes (Expressions + Statements)
struct NumberNode   { double value; };
struct VariableNode { SymbolId sym; };
struct UnaryNode    { UnaryOp op; NodeId operand; };
struct BinaryNode   { BinaryOp op; NodeId lhs; NodeId rhs; };
struct AssignNode   { SymbolId sym; NodeId rhs; bool is_const_decl; };
struct BlockNode    { uint32_t stmt_start; uint32_t stmt_count; };

using AstNode = std::variant<
    NumberNode, VariableNode, UnaryNode, BinaryNode, AssignNode, BlockNode
>;

template<class... Ts> struct overloaded : Ts... { using Ts::operator()...; };

class AstArena {
protected:

#pragma region Properties

    std::vector<AstNode> nodes_;
    std::vector<NodeId> stmt_list_; // Contiguous storage for BlockNode children

#pragma endregion

#pragma region Methods

    [[nodiscard]] const double* as_const(const NodeId id) const {
        if (const auto* num = std::get_if<NumberNode>(&nodes_[id]))
            return &num->value;
        return nullptr;
    }

    static bool is_truthy(const double v) { return v != 0.0; }
    static bool is_zero(const double* v) { return v && *v == 0.0; }
    static bool is_one(const double* v)  { return v && *v == 1.0; }

    // Structural equality check (used for identities like x - x -> 0, x == x -> 1)
    [[nodiscard]] constexpr bool is_same_expr(const NodeId a, const NodeId b) const noexcept {
        if (a == b)
            return true;
        if (nodes_[a].index() != nodes_[b].index())
            return false;

        return std::visit(overloaded{
            [&](const NumberNode& na) { return na.value == std::get<NumberNode>(nodes_[b]).value; },
            [&](const VariableNode& va) { return va.sym == std::get<VariableNode>(nodes_[b]).sym; },
            [&](const UnaryNode& ua) {
                const auto&[op, operand] = std::get<UnaryNode>(nodes_[b]);
                return ua.op == op && is_same_expr(ua.operand, operand);
            },
            [&](const BinaryNode& ba) {
                const auto&[op, lhs, rhs] = std::get<BinaryNode>(nodes_[b]);
                return ba.op == op && is_same_expr(ba.lhs, lhs) && is_same_expr(ba.rhs, rhs);
            },
            [](const auto&) { return false; } // Assignments/blocks have side effects
        }, nodes_[a]);
    }

#pragma endregion

public:

#pragma region Methods

    [[nodiscard]] const AstNode& get(const NodeId id) const noexcept { return nodes_[id]; }

#pragma region Make

    NodeId make_number(const double val) {
        nodes_.emplace_back(NumberNode{val});
        return static_cast<NodeId>(nodes_.size() - 1);
    }

    NodeId make_var(const SymbolId sym) {
        nodes_.emplace_back(VariableNode{sym});
        return static_cast<NodeId>(nodes_.size() - 1);
    }

    NodeId make_unary(const UnaryOp op, const NodeId operand) {
        nodes_.emplace_back(UnaryNode{ .op = op, .operand = operand });
        return static_cast<NodeId>(nodes_.size() - 1);
    }

    NodeId make_binary(const BinaryOp op, const NodeId lhs, const NodeId rhs) {
        nodes_.emplace_back(BinaryNode{ .op = op, .lhs = lhs, .rhs = rhs });
        return static_cast<NodeId>(nodes_.size() - 1);
    }

    NodeId make_assign(const SymbolId sym, const NodeId rhs, const bool is_const_decl = false) {
        nodes_.emplace_back(AssignNode{ .sym = sym, .rhs = rhs, .is_const_decl = is_const_decl });
        return static_cast<NodeId>(nodes_.size() - 1);
    }

    NodeId make_block(std::span<const NodeId> stmts) {
        const auto start = static_cast<uint32_t>(stmt_list_.size());
        stmt_list_.insert(stmt_list_.end(), stmts.begin(), stmts.end());
        nodes_.emplace_back(BlockNode{ .stmt_start = start, .stmt_count = static_cast<uint32_t>(stmts.size()) });
        return static_cast<NodeId>(nodes_.size() - 1);
    }

#pragma endregion

    // Algebraic, Logical, and `const`-Propagation Simplifier
    NodeId simplify(NodeId id, std::vector<SymbolInfo>& symbols) {
        AstNode node = nodes_[id]; // Copy by value to avoid vector reallocation invalidation

        return std::visit(overloaded{
            [id](const NumberNode&) -> NodeId { return id; },

            // Inline `const` variables whose values are statically known
            [this, id, &symbols](const VariableNode& var) -> NodeId {
                if (const auto& info = symbols[var.sym]; info.is_const && info.has_const_value)
                    return make_number(info.const_value);
                return id;
            },

            [this, id, &symbols](const UnaryNode& un) -> NodeId {
                const NodeId op_id = simplify(un.operand, symbols);
                if (const double* val = as_const(op_id)) {
                    switch (un.op) {
                        case UnaryOp::Negate:     return make_number(-(*val));
                        case UnaryOp::Plus:       return make_number(+(*val));
                        case UnaryOp::LogicalNot: return make_number(is_truthy(*val) ? 0.0 : 1.0);
                    }
                }
                // Double negation / double logical-not cancellation: --x -> x, !!x -> normalized bool
                if (const auto* inner = std::get_if<UnaryNode>(&nodes_[op_id]))
                    if (un.op == UnaryOp::Negate && inner->op == UnaryOp::Negate)
                        return inner->operand;
                if (un.op == UnaryOp::Plus)
                    return op_id; // +x -> x
                return (op_id == un.operand) ? id : make_unary(un.op, op_id);
            },

            [this, id, &symbols](const BinaryNode& bin) -> NodeId {
                const NodeId lhs = simplify(bin.lhs, symbols);
                const NodeId rhs = simplify(bin.rhs, symbols);
                const double* l = as_const(lhs);
                const double* r = as_const(rhs);

                // 1. Full Constant Folding
                if (l && r) {
                    switch (bin.op) {
                        case BinaryOp::Add: return make_number(*l + *r);
                        case BinaryOp::Sub: return make_number(*l - *r);
                        case BinaryOp::Mul: return make_number(*l * *r);
                        case BinaryOp::Div:
                            if (*r == 0.0) throw std::runtime_error("Division by zero in simplify()");
                            return make_number(*l / *r);
                        case BinaryOp::Eq:  return make_number((*l == *r) ? 1.0 : 0.0);
                        case BinaryOp::Neq: return make_number((*l != *r) ? 1.0 : 0.0);
                        case BinaryOp::Lt:  return make_number((*l <  *r) ? 1.0 : 0.0);
                        case BinaryOp::Le:  return make_number((*l <= *r) ? 1.0 : 0.0);
                        case BinaryOp::Gt:  return make_number((*l >  *r) ? 1.0 : 0.0);
                        case BinaryOp::Ge:  return make_number((*l >= *r) ? 1.0 : 0.0);
                        case BinaryOp::LogicalAnd: return make_number((is_truthy(*l) && is_truthy(*r)) ? 1.0 : 0.0);
                        case BinaryOp::LogicalOr:  return make_number((is_truthy(*l) || is_truthy(*r)) ? 1.0 : 0.0);
                    }
                }

                // 2. Algebraic Identities
                switch (bin.op) {
                    case BinaryOp::Add:
                        if (is_zero(r)) return lhs; // x + 0 -> x
                        if (is_zero(l)) return rhs; // 0 + x -> x
                        break;
                    case BinaryOp::Sub:
                        if (is_zero(r)) return lhs;                   // x - 0 -> x
                        if (is_zero(l)) return make_unary(UnaryOp::Negate, rhs); // 0 - x -> -x
                        if (is_same_expr(lhs, rhs)) return make_number(0.0);     // x - x -> 0
                        break;
                    case BinaryOp::Mul:
                        if (is_zero(l) || is_zero(r)) return make_number(0.0);   // x * 0 -> 0
                        if (is_one(r)) return lhs;                               // x * 1 -> x
                        if (is_one(l)) return rhs;                               // 1 * x -> x
                        break;
                    case BinaryOp::Div:
                        if (is_zero(l)) return make_number(0.0);                 // 0 / x -> 0
                        if (is_one(r)) return lhs;                               // x / 1 -> x
                        if (is_same_expr(lhs, rhs)) return make_number(1.0);     // x / x -> 1
                        break;

                    // 3. Logical Short-Circuit & Reflexive Identities
                    case BinaryOp::LogicalAnd:
                        if (l && !is_truthy(*l)) return make_number(0.0); // 0 && x -> 0
                        if (r && !is_truthy(*r)) return make_number(0.0); // x && 0 -> 0
                        if (l && is_truthy(*l))  return rhs;              // 1 && x -> x (preserves truthiness)
                        if (is_same_expr(lhs, rhs)) return lhs;           // x && x -> x
                        break;
                    case BinaryOp::LogicalOr:
                        if (l && is_truthy(*l))  return make_number(1.0); // 1 || x -> 1
                        if (r && is_truthy(*r))  return make_number(1.0); // x || 1 -> 1
                        if (l && !is_truthy(*l)) return rhs;              // 0 || x -> x
                        if (is_same_expr(lhs, rhs)) return lhs;           // x || x -> x
                        break;
                    case BinaryOp::Eq:
                    case BinaryOp::Le:
                    case BinaryOp::Ge:
                        if (is_same_expr(lhs, rhs)) return make_number(1.0); // x == x -> 1
                        break;
                    case BinaryOp::Neq:
                    case BinaryOp::Lt:
                    case BinaryOp::Gt:
                        if (is_same_expr(lhs, rhs)) return make_number(0.0); // x != x -> 0
                        break;
                }
                return (lhs == bin.lhs && rhs == bin.rhs) ? id : make_binary(bin.op, lhs, rhs);
            },
            [this, id, &symbols](const AssignNode& assign) -> NodeId {
                const NodeId rhs = simplify(assign.rhs, symbols);
                // Record compile-time constant value if this is a const binding
                if (assign.is_const_decl) {
                    if (const double* val = as_const(rhs)) {
                        symbols[assign.sym].has_const_value = true;
                        symbols[assign.sym].const_value = *val;
                    }
                }
                return (rhs == assign.rhs) ? id : make_assign(assign.sym, rhs, assign.is_const_decl);
            },
            [this, id, &symbols](const BlockNode& block) -> NodeId {
                std::vector new_stmts;
                new_stmts.reserve(block.stmt_count);
                bool changed = false;
                for (uint32_t i = 0; i < block.stmt_count; ++i) {
                    const NodeId old_stmt = stmt_list_[block.stmt_start + i];
                    NodeId opt_stmt = simplify(old_stmt, symbols);
                    if (opt_stmt != old_stmt)
                        changed = true;
                    new_stmts.push_back(opt_stmt);
                }
                return changed ? make_block(new_stmts) : id;
            }}, node);
    }

    // Tree-Walking Evaluator (returns value of the final statement)
    double eval(const NodeId id, std::vector& env) const {
        return std::visit(overloaded{
            [](const NumberNode& num) -> double { return num.value; },
            [&env](const VariableNode& var) -> double { return env[var.sym]; },
            [this, &env](const UnaryNode& un) -> double {
                double value = eval(un.operand, env);
                switch (un.op) {
                    case UnaryOp::Negate:     return -value;
                    case UnaryOp::Plus:       return +value;
                    case UnaryOp::LogicalNot: return is_truthy(value) ? 0.0 : 1.0;
                }
                return 0.0;
            },
            [this, &env](const BinaryNode& bin) -> double {
                // Short-circuit logical operators before evaluating RHS
                if (bin.op == BinaryOp::LogicalAnd)
                    return is_truthy(eval(bin.lhs, env)) && is_truthy(eval(bin.rhs, env)) ? 1.0 : 0.0;
                if (bin.op == BinaryOp::LogicalOr)
                    return is_truthy(eval(bin.lhs, env)) || is_truthy(eval(bin.rhs, env)) ? 1.0 : 0.0;
                double l = eval(bin.lhs, env);
                double r = eval(bin.rhs, env);
                switch (bin.op) {
                    case BinaryOp::Add: return l + r;
                    case BinaryOp::Sub: return l - r;
                    case BinaryOp::Mul: return l * r;
                    case BinaryOp::Div:
                        if (r == 0.0)
                            throw std::runtime_error("Division by zero");
                        return l / r;
                    case BinaryOp::Eq:  return (l == r) ? 1.0 : 0.0;
                    case BinaryOp::Neq: return (l != r) ? 1.0 : 0.0;
                    case BinaryOp::Lt:  return (l <  r) ? 1.0 : 0.0;
                    case BinaryOp::Le:  return (l <= r) ? 1.0 : 0.0;
                    case BinaryOp::Gt:  return (l >  r) ? 1.0 : 0.0;
                    case BinaryOp::Ge:  return (l >= r) ? 1.0 : 0.0;
                    default: return 0.0;
                }
            },
            [this, &env](const AssignNode& assign) -> double {
                double val = eval(assign.rhs, env);
                env[assign.sym] = val;
                return val;
            },
            [this, &env](const BlockNode& block) -> double {
                double last = 0.0;
                for (uint32_t i = 0; i < block.stmt_count; ++i)
                    last = eval(stmt_list_[block.stmt_start + i], env);
                return last;
            }}, nodes_[id]);
    }

#pragma endregion

};