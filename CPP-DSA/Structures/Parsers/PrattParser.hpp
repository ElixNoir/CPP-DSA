#pragma once

#include "Lexer.hpp"
#include "Lists/Stack.hpp"
#include "Trees/AbstractSyntaxTree.hpp"

namespace DSA { // TODO

    class PrattParser {
    public:

        using ContainerPolicy = ContainerPolicy<HeapStoragePolicy<>>;

    protected:

        using INDEX = uint32_t;
        using Symbols = Stack<ContainerPolicy, AbstractSyntaxTree<ContainerPolicy>::SymbolInfo>;

#pragma region Properties

        Lexer lexer_;
        StringInterner& interner_; // TODO
        AbstractSyntaxTree<ContainerPolicy>& arena_;
        Symbols& symbols_; // TODO
        Lexer::Token current_;

#pragma endregion

#pragma region Methods

        Lexer::Token advance() {
            const Lexer::Token prev = current_;
            current_ = lexer_.next();
            return prev;
        }

        void ensure_symbol_slot(const SymbolId id) const {
            if (id >= symbols_.get_size())
                symbols_.grow(id + 1);
        }

        Lexer::Token expect(const Lexer::TokenKind kind, const char* msg) {
            if (current_.kind != kind)
                throw std::runtime_error(msg);
            return advance();
        }

        static uint8_t prefix_bp(const Lexer::TokenKind kind) {
            switch (kind) {
                case Lexer::TokenKind::Plus:
                case Lexer::TokenKind::Minus:
                case Lexer::TokenKind::Bang:
                    return 80;
                default:
                    return 0;
            }
        }

        // Precedence hierarchy (C-style):
        // = (10) < || (20) < && (30) < == != (40) < < <= > >= (50) < + - (60) < * / (70) < unary (80)
        static std::pair<uint8_t, uint8_t> infix_bp(const Lexer::TokenKind kind) {
            switch (kind) {
                case Lexer::TokenKind::Equal:    return {10, 10}; // Right-associative
                case Lexer::TokenKind::PipePipe: return {20, 21};
                case Lexer::TokenKind::AmpAmp:   return {30, 31};
                case Lexer::TokenKind::EqEq:
                case Lexer::TokenKind::BangEq:   return {40, 41};
                case Lexer::TokenKind::Lt:
                case Lexer::TokenKind::LtEq:
                case Lexer::TokenKind::Gt:
                case Lexer::TokenKind::GtEq:     return {50, 51};
                case Lexer::TokenKind::Plus:
                case Lexer::TokenKind::Minus:    return {60, 61};
                case Lexer::TokenKind::Star:
                case Lexer::TokenKind::Slash:    return {70, 71};
                default:                  return {0, 0};
            }
        }

        NodeId parse_prefix() {
            switch (auto [kind, text, number_val] = advance(); kind) {
                case Lexer::TokenKind::Number:
                    return arena_.make_number(number_val);

                case Lexer::TokenKind::Identifier: {
                    const SymbolId sym = interner_.intern(text);
                    ensure_symbol_slot(sym);
                    return arena_.make_var(sym);
                }

                case Lexer::TokenKind::LParen: {
                    const NodeId inner = parse_expr(0);
                    expect(Lexer::TokenKind::RParen, "Expected ')'");
                    return inner;
                }

                case Lexer::TokenKind::Plus:
                case Lexer::TokenKind::Minus:
                case Lexer::TokenKind::Bang: {
                    const NodeId operand = parse_expr(prefix_bp(kind));
                    const UnaryOp op = (kind == Lexer::TokenKind::Minus) ? UnaryOp::Negate
                               : (kind == Lexer::TokenKind::Bang)  ? UnaryOp::LogicalNot
                                                                : UnaryOp::Plus;
                    return arena_.make_unary(op, operand);
                }

                default:
                    throw std::runtime_error("Unexpected token in expression: '" + std::string(text) + "'");
            }
        }

        // Parses either `const <ident> = <expr>` or a standard expression statement
        NodeId parse_statement() {
            if (current_.kind == Lexer::TokenKind::KwConst) {
                advance(); // consume 'const'
                const Lexer::Token ident = expect(Lexer::TokenKind::Identifier, "Expected identifier after 'const'");
                const SymbolId sym = interner_.intern(ident.text);
                ensure_symbol_slot(sym);

                if (symbols_[sym].is_declared)
                    throw std::runtime_error("Redeclaration of symbol: " + std::string(ident.text));
                expect(Lexer::TokenKind::Equal, "Expected '=' in const declaration");

                symbols_[sym].is_const = true;
                symbols_[sym].is_declared = true;

                const NodeId rhs = parse_expr(0);
                return arena_.make_assign(sym, rhs, /*is_const_decl=*/true);
            }
            return parse_expr(0);
        }

#pragma endregion

    public:

#pragma region Constructors
        
        PrattParser(const std::string_view source, StringInterner& interner, AbstractSyntaxTree& arena, Symbols& symbols)
        : lexer_(source), interner_(interner), arena_(arena), symbols_(symbols) {
            current_ = lexer_.next();
        }
        
#pragma endregion

#pragma region Methods
        
        // Parses a semicolon-separated multi-statement program into a BlockNode
        NodeId parse_program() {
            Stack<ContainerPolicy<HeapStoragePolicy<INDEX>>, NodeId> stmts;

            while (current_.kind != Lexer::TokenKind::End) {
                if (current_.kind == Lexer::TokenKind::Semicolon) {
                    advance(); // skip empty statements
                    continue;
                }

                stmts.push(parse_statement());
                if (current_.kind != Lexer::TokenKind::End)
                    expect(Lexer::TokenKind::Semicolon, "Expected ';' between statements");
            }

            return arena_.make_block(std::span<const NodeId>(stmts));
        }

        NodeId parse_expr(const uint8_t min_bp) {
            NodeId lhs = parse_prefix();

            while (true) {
                auto [l_bp, r_bp] = infix_bp(current_.kind);
                if (l_bp == 0 || l_bp < min_bp)
                    break;

                Lexer::Token op_tok = advance();

                if (op_tok.kind == Lexer::TokenKind::Equal) {
                    const auto* var_node = std::get_if<VariableNode>(&arena_.get(lhs));
                    if (!var_node)
                        throw std::runtime_error("Invalid assignment target");

                    const SymbolId target = var_node->sym;
                    if (symbols_[target].is_const)
                        throw std::runtime_error("Cannot reassign const variable: " + std::string(interner_.resolve(target)));

                    symbols_[target].is_declared = true;
                    const NodeId rhs = parse_expr(r_bp);
                    lhs = arena_.make_assign(target, rhs, /*is_const_decl=*/false);

                    continue;
                }

                const NodeId rhs = parse_expr(r_bp);
                const BinaryOp op = [&] {
                    switch (op_tok.kind) {
                        case Lexer::TokenKind::Plus:     return BinaryOp::Add;
                        case Lexer::TokenKind::Minus:    return BinaryOp::Sub;
                        case Lexer::TokenKind::Star:     return BinaryOp::Mul;
                        case Lexer::TokenKind::Slash:    return BinaryOp::Div;
                        case Lexer::TokenKind::EqEq:     return BinaryOp::Eq;
                        case Lexer::TokenKind::BangEq:   return BinaryOp::Neq;
                        case Lexer::TokenKind::Lt:       return BinaryOp::Lt;
                        case Lexer::TokenKind::LtEq:     return BinaryOp::Le;
                        case Lexer::TokenKind::Gt:       return BinaryOp::Gt;
                        case Lexer::TokenKind::GtEq:     return BinaryOp::Ge;
                        case Lexer::TokenKind::AmpAmp:   return BinaryOp::LogicalAnd;
                        case Lexer::TokenKind::PipePipe: return BinaryOp::LogicalOr;
                        default: throw std::logic_error("Unreachable operator");
                    }
                }();
                lhs = arena_.make_binary(op, lhs, rhs);
            }

            return lhs;
        }
        
#pragma endregion
        
    };

}
