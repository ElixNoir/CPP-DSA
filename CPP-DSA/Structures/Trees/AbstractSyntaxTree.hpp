#pragma once

#include "Lists/Stack.hpp"

#include <string>
#include <variant>

/*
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
*/

namespace DSA {

    template <concepts::ContainerPolicy CONTAINER_POLICY>
    class AbstractSyntaxTree {
    public:
        
#pragma region Definitions
        
        using INDEX = CONTAINER_POLICY::INDEX;

        using SymbolId = uint32_t;

        enum class BinaryOp : uint8_t {

            Add, Subtract, Multiply, Divide,
            Equal, NotEqual, LessThan, LessThanOrEqual, GreaterThan, GreaterThanOrEqual,
            LogicalAnd, LogicalOr

        };

        enum class UnaryOp : uint8_t {

            Negate,
            Plus,
            LogicalNot

        };

        struct SymbolInfo {

            bool is_const = false;
            bool is_declared = false;
            bool has_const_value = false;
            double const_value = 0.0;

        };

        struct NumberNode { double value; };
        struct VariableNode { SymbolId symbolIndex; };
        struct UnaryNode { UnaryOp op; INDEX operand; };
        struct BinaryNode { BinaryOp op; INDEX lhs; INDEX rhs; };
        struct AssignNode { SymbolId symbolIndex; INDEX rhs; bool is_const_decl; };
        struct BlockNode { uint32_t stmt_start; uint32_t stmt_count; };

        template<class... Ts> struct overloaded : Ts... { using Ts::operator()...; };

        using Node = std::variant<NumberNode, VariableNode, UnaryNode, BinaryNode, AssignNode, BlockNode>;

#pragma endregion

    protected:

#pragma region Properties

        Stack<CONTAINER_POLICY, Node> nodes;
        Stack<CONTAINER_POLICY, INDEX> stmt_list; // Contiguous storage for BlockNode children
        Stack<CONTAINER_POLICY, INDEX> stmt_cache;

#pragma endregion

#pragma region Methods

        [[nodiscard]] const double* as_const(const INDEX index) const {
            if (const auto* num = std::get_if<NumberNode>(&nodes[index]))
                return &num->value;
            return nullptr;
        }

        [[nodiscard]] constexpr static bool is_truthy(const double value) noexcept { return value != 0.0; }
        [[nodiscard]] constexpr static bool is_zero(const double* value) noexcept { return value && *value == 0.0; }
        [[nodiscard]] constexpr static bool is_one(const double* value) noexcept { return value && *value == 1.0; }

        /// @brief Structural equality check (used for identities like x - x -> 0, x == x -> 1)
        [[nodiscard]] constexpr bool is_same_expression(const INDEX a, const INDEX b) const noexcept {
            if (a == b)
                return true;
            if (nodes[a].index() != nodes[b].index())
                return false;

            return std::visit(overloaded{
                [&](const NumberNode& node) { return node.value == std::get<NumberNode>(nodes[b]).value; },
                [&](const VariableNode& node) { return node.symbolIndex == std::get<VariableNode>(nodes[b]).symbolIndex; },
                [&](const UnaryNode& node) {
                    const auto&[op, operand] = std::get<UnaryNode>(nodes[b]);
                    return node.op == op && is_same_expression(node.operand, operand);
                },
                [&](const BinaryNode& node) {
                    const auto&[op, lhs, rhs] = std::get<BinaryNode>(nodes[b]);
                    return node.op == op && is_same_expression(node.lhs, lhs) && is_same_expression(node.rhs, rhs);
                },
                [](const auto&) { return false; } // Assignments/blocks have side effects
            }, nodes[a]);
        }

#pragma endregion

    public:

#pragma region Constructors

        explicit AbstractSyntaxTree(const INDEX initialCapacity) : nodes(initialCapacity), stmt_list(initialCapacity), stmt_cache(initialCapacity) {}

#pragma endregion

#pragma region Methods

#pragma region Getters

        [[nodiscard]] const Node& get(const INDEX index) const noexcept { return nodes[index]; }

#pragma endregion

#pragma region Make Nodes

        [[nodiscard]] constexpr INDEX make_number(const double value) noexcept {
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(NumberNode{value});
            return index;
        }

        [[nodiscard]] constexpr INDEX make_variable(const SymbolId symbolIndex) noexcept {
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(VariableNode{symbolIndex});
            return index;
        }

        [[nodiscard]] constexpr INDEX make_unary(const UnaryOp op, const INDEX operand) noexcept {
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(UnaryNode{ .op = op, .operand = operand });
            return index;
        }

        [[nodiscard]] constexpr INDEX make_binary(const BinaryOp op, const INDEX lhs, const INDEX rhs) noexcept {
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(BinaryNode{ .op = op, .lhs = lhs, .rhs = rhs });
            return index;
        }

        [[nodiscard]] constexpr INDEX make_assign(const SymbolId symbol, const INDEX rhs, const bool is_const_decl = false) noexcept {
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(AssignNode{ .symbolIndex = symbol, .rhs = rhs, .is_const_decl = is_const_decl });
            return index;
        }

        [[nodiscard]] constexpr INDEX make_block() {
            const auto start = static_cast<uint32_t>(stmt_list.get_size());
            stmt_list.add_many(stmt_cache.begin(), stmt_cache.end());
            const INDEX index = nodes.get_size();
            if constexpr (nodes.is_dynamic)
                if (!nodes.can_add())
                    nodes.expand();
            nodes.emplace(BlockNode{ .stmt_start = start, .stmt_count = static_cast<uint32_t>(stmt_cache.get_size()) });
            return index;
        }

#pragma endregion

        /// @brief Tree-Walking Evaluator (returns value of the final statement)
        [[nodiscard]] constexpr double evaluate(const INDEX index, Stack<CONTAINER_POLICY, double>& environment) const noexcept {
            return std::visit(overloaded{
                [](const NumberNode& node) -> double { return node.value; },
                [&environment](const VariableNode& node) -> double { return environment[node.symbolIndex]; },
                [this, &environment](const UnaryNode& node) -> double {
                    const double value = evaluate(node.operand, environment);
                    switch (node.op) {
                        case UnaryOp::Negate: return -value;
                        case UnaryOp::Plus: return +value;
                        case UnaryOp::LogicalNot: return is_truthy(value) ? 0.0 : 1.0;
                        default:;
                    }
                    return 0.0;
                },
                [this, &environment](const BinaryNode& node) -> double {
                    // Short-circuit logical operators before evaluating RHS
                    if (node.op == BinaryOp::LogicalAnd)
                        return is_truthy(evaluate(node.lhs, environment)) && is_truthy(evaluate(node.rhs, environment)) ? 1.0 : 0.0;
                    if (node.op == BinaryOp::LogicalOr)
                        return is_truthy(evaluate(node.lhs, environment)) || is_truthy(evaluate(node.rhs, environment)) ? 1.0 : 0.0;

                    const double left = evaluate(node.lhs, environment);
                    const double right = evaluate(node.rhs, environment);
                    switch (node.op) { // Arithmetic & logical operators
                        case BinaryOp::Add: return left + right;
                        case BinaryOp::Subtract: return left - right;
                        case BinaryOp::Multiply: return left * right;
                        case BinaryOp::Divide:
                            if (right == 0.0)
                                throw std::runtime_error("Division by zero");
                            return left / right;
                        case BinaryOp::Equal: return (left == right) ? 1.0 : 0.0;
                        case BinaryOp::NotEqual: return (left != right) ? 1.0 : 0.0;
                        case BinaryOp::LessThan: return (left <  right) ? 1.0 : 0.0;
                        case BinaryOp::LessThanOrEqual: return (left <= right) ? 1.0 : 0.0;
                        case BinaryOp::GreaterThan: return (left >  right) ? 1.0 : 0.0;
                        case BinaryOp::GreaterThanOrEqual: return (left >= right) ? 1.0 : 0.0;
                        default: return 0.0;
                    }
                },
                [this, &environment](const AssignNode& node) -> double {
                    const double value = evaluate(node.rhs, environment);
                    environment[node.symbolIndex] = value;
                    return value;
                },
                [this, &environment](const BlockNode& node) -> double {
                    double last = 0.0;
                    for (uint32_t i = 0; i < node.stmt_count; ++i)
                        last = evaluate(stmt_list[node.stmt_start + i], environment);
                    return last;
                }}, nodes[index]);
        }

        /// @brief Algebraic, Logical, and 'const'-Propagation Simplifier
        [[nodiscard]] constexpr INDEX simplify(const INDEX index, Stack<CONTAINER_POLICY, SymbolInfo>& symbols) noexcept {
            Node n = nodes[index]; // Copy by value to avoid vector reallocation invalidation

            return std::visit(overloaded{
                [index](const NumberNode&) -> INDEX { return index; },

                // Inline 'const' variables whose values are statically known
                [this, index, &symbols](const VariableNode& node) -> INDEX {
                    if (const auto& info = symbols[node.symbolIndex]; info.is_const && info.has_const_value)
                        return make_number(info.const_value);
                    return index;
                },

                [this, index, &symbols](const UnaryNode& node) -> INDEX {
                    const INDEX operatorIndex = simplify(node.operand, symbols);
                    if (const double* value = as_const(operatorIndex)) {
                        switch (node.op) {
                            case UnaryOp::Negate: return make_number(-(*value));
                            case UnaryOp::Plus: return make_number(+(*value));
                            case UnaryOp::LogicalNot: return make_number(is_truthy(*value) ? 0.0 : 1.0);
                            default:;
                        }
                    }

                    // Double negation / double logical-not cancellation: --x -> x, !!x -> normalized bool
                    if (const auto* inner = std::get_if<UnaryNode>(&nodes[operatorIndex]))
                        if (node.op == UnaryOp::Negate && inner->op == UnaryOp::Negate)
                            return inner->operand;
                    if (node.op == UnaryOp::Plus)
                        return operatorIndex; // +x -> x
                    return (operatorIndex == node.operand) ? index : make_unary(node.op, operatorIndex);
                },

                [this, index, &symbols](const BinaryNode& node) -> INDEX {
                    const INDEX lhs = simplify(node.lhs, symbols);
                    const INDEX rhs = simplify(node.rhs, symbols);
                    const double* left = as_const(lhs);
                    const double* right = as_const(rhs);

#pragma region Constant Folding
                    if (left && right) {
                        switch (node.op) {
                            case BinaryOp::Add: return make_number(*left + *right);
                            case BinaryOp::Subtract: return make_number(*left - *right);
                            case BinaryOp::Multiply: return make_number(*left * *right);
                            case BinaryOp::Divide:
                                if (*right == 0.0)
                                    throw std::runtime_error("Division by zero in simplify()");
                                return make_number(*left / *right);
                            case BinaryOp::Equal: return make_number((*left == *right) ? 1.0 : 0.0);
                            case BinaryOp::NotEqual: return make_number((*left != *right) ? 1.0 : 0.0);
                            case BinaryOp::LessThan: return make_number((*left <  *right) ? 1.0 : 0.0);
                            case BinaryOp::LessThanOrEqual: return make_number((*left <= *right) ? 1.0 : 0.0);
                            case BinaryOp::GreaterThan: return make_number((*left >  *right) ? 1.0 : 0.0);
                            case BinaryOp::GreaterThanOrEqual: return make_number((*left >= *right) ? 1.0 : 0.0);
                            case BinaryOp::LogicalAnd: return make_number((is_truthy(*left) && is_truthy(*right)) ? 1.0 : 0.0);
                            case BinaryOp::LogicalOr: return make_number((is_truthy(*left) || is_truthy(*right)) ? 1.0 : 0.0);
                            default:;
                        }
                    }
#pragma endregion

#pragma region Algebraic Identities
                    switch (node.op) {
                        case BinaryOp::Add:
                            if (is_zero(right)) return lhs; // x + 0 -> x
                            if (is_zero(left)) return rhs; // 0 + x -> x
                            break;
                        case BinaryOp::Subtract:
                            if (is_zero(right)) return lhs; // x - 0 -> x
                            if (is_zero(left)) return make_unary(UnaryOp::Negate, rhs); // 0 - x -> -x
                            if (is_same_expression(lhs, rhs)) return make_number(0.0); // x - x -> 0
                            break;
                        case BinaryOp::Multiply:
                            if (is_zero(left) || is_zero(right)) return make_number(0.0); // x * 0 -> 0
                            if (is_one(right)) return lhs; // x * 1 -> x
                            if (is_one(left)) return rhs; // 1 * x -> x
                            break;
                        case BinaryOp::Divide:
                            if (is_zero(left)) return make_number(0.0); // 0 / x -> 0
                            if (is_one(right)) return lhs; // x / 1 -> x
                            if (is_same_expression(lhs, rhs)) return make_number(1.0); // x / x -> 1
                            break;

                        // 3. Logical Short-Circuit & Reflexive Identities
                        case BinaryOp::LogicalAnd:
                            if (left && !is_truthy(*left)) return make_number(0.0); // 0 && x -> 0
                            if (right && !is_truthy(*right)) return make_number(0.0); // x && 0 -> 0
                            if (left && is_truthy(*left)) return rhs; // 1 && x -> x (preserves truthiness)
                            if (is_same_expression(lhs, rhs)) return lhs; // x && x -> x
                            break;
                        case BinaryOp::LogicalOr:
                            if (left && is_truthy(*left)) return make_number(1.0); // 1 || x -> 1
                            if (right && is_truthy(*right)) return make_number(1.0); // x || 1 -> 1
                            if (left && !is_truthy(*left)) return rhs; // 0 || x -> x
                            if (is_same_expression(lhs, rhs)) return lhs; // x || x -> x
                            break;
                        case BinaryOp::Equal:
                        case BinaryOp::LessThanOrEqual:
                        case BinaryOp::GreaterThanOrEqual:
                            if (is_same_expression(lhs, rhs)) return make_number(1.0); // x == x -> 1
                            break;
                        case BinaryOp::NotEqual:
                        case BinaryOp::LessThan:
                        case BinaryOp::GreaterThan:
                            if (is_same_expression(lhs, rhs)) return make_number(0.0); // x != x -> 0
                            break;
                        default:;
                    }
                    return (lhs == node.lhs && rhs == node.rhs) ? index : make_binary(node.op, lhs, rhs);
                },
                [this, index, &symbols](const AssignNode& node) -> INDEX {
                    const INDEX rhs = simplify(node.rhs, symbols);
                    // Record compile-time constant value if this is a const binding
                    if (node.is_const_decl) {
                        if (const double* value = as_const(rhs)) {
                            symbols[node.symbolIndex].has_const_value = true;
                            symbols[node.symbolIndex].const_value = *value;
                        }
                    }
                    return (rhs == node.rhs) ? index : make_assign(node.symbolIndex, rhs, node.is_const_decl);
                },
                [this, index, &symbols](const BlockNode& node) -> INDEX {
                    bool changed = false;
                    for (uint32_t i = 0; i < node.stmt_count; ++i) {
                        const INDEX oldSTMT = stmt_list[node.stmt_start + i];
                        const INDEX optSTMT = simplify(oldSTMT, symbols);
                        if (optSTMT != oldSTMT)
                            changed = true;
                        if constexpr (stmt_cache.is_dynamic)
                            if (!stmt_cache.can_push())
                                stmt_cache.expand();
                        stmt_cache.push(optSTMT);
                    }
                    return changed ? make_block() : index;
                }}, n);
#pragma endregion
        }

#pragma region Testing

        [[nodiscard]] static bool run_tests() {
            AbstractSyntaxTree tree(16);
            Stack<CONTAINER_POLICY, double> environment(4);
            Stack<CONTAINER_POLICY, SymbolInfo> symbols(4);
            environment.push(0.0);

            const INDEX two = tree.make_number(2.0);
            const INDEX three = tree.make_number(3.0);
            const INDEX sum = tree.make_binary(BinaryOp::Add, two, three);
            if (const INDEX negated = tree.make_unary(UnaryOp::Negate, two);
                tree.evaluate(sum, environment) != 5.0 || tree.evaluate(negated, environment) != -2.0)
                return false;

            if (const INDEX simplified = tree.simplify(sum, symbols);
                tree.evaluate(simplified, environment) != 5.0)
                return false;

            const INDEX variable = tree.make_variable(0);
            const INDEX assignment = tree.make_assign(0, sum, true);
            if (tree.evaluate(assignment, environment) != 5.0 || environment[0] != 5.0)
                return false;
            symbols.push(SymbolInfo{});
            [[maybe_unused]] const INDEX simplifiedAssignment = tree.simplify(assignment, symbols);

            tree.stmt_cache.push(assignment);
            const INDEX block = tree.make_block();
            return tree.evaluate(block, environment) == 5.0
                && tree.evaluate(variable, environment) == 5.0;
        }

#pragma endregion

#pragma endregion

    };

}