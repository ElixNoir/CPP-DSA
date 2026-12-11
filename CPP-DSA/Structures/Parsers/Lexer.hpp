#pragma once

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace DSA {

    class Lexer {
    public:

    #pragma region Definitions

        enum class TokenKind : uint8_t {

            End, Semicolon,
            Number, Identifier, KwConst,
            Plus, Minus, Star, Slash, Bang,
            Equal, EqEq, BangEq, Lt, LtEq, Gt, GtEq,
            AmpAmp, PipePipe,
            LParen, RParen

        };

        struct Token {

            TokenKind kind;
            std::string_view text;
            double number_val = 0.0;

        };

    #pragma endregion

    protected:

    #pragma region Properties

        std::string_view source_string;
        std::size_t cursor = 0;

    #pragma endregion

    #pragma region Methods

        constexpr void skip_whitespace_and_comments() noexcept {
            while (cursor < source_string.size()) {
                if (std::isspace(static_cast<unsigned char>(source_string[cursor])))
                    ++cursor;
                else if (cursor + 1 < source_string.size() && source_string[cursor] == '/' && source_string[cursor + 1] == '/')
                    while (cursor < source_string.size() && source_string[cursor] != '\n')
                        ++cursor;
                else
                    break;
            }
        }

        constexpr bool match(const char expected) noexcept {
            if (cursor < source_string.size() && source_string[cursor] == expected) {
                ++cursor;
                return true;
            }

            return false;
        }

    #pragma endregion

        public:

    #pragma region Constructors

        constexpr explicit Lexer(const std::string_view src) : source_string(src) {}

    #pragma endregion

    #pragma region Methods

        Token next() {
            skip_whitespace_and_comments();
            if (cursor >= source_string.size())
                return { .kind = TokenKind::End, .text = {} };

            const size_t start = cursor++;
            const char character = source_string[start];

            if (std::isdigit(static_cast<unsigned char>(character)) || character == '.') {
                while (cursor < source_string.size() && (std::isdigit(static_cast<unsigned char>(source_string[cursor])) || source_string[cursor] == '.'))
                    ++cursor;

                const std::string_view num_str = source_string.substr(start, cursor - start);
                double value = 0.0;
                if (std::from_chars(num_str.data(), num_str.data() + num_str.size(), value).ec != std::errc{})
                    throw std::runtime_error("Invalid number: " + std::string(num_str));
                return { .kind = TokenKind::Number, .text = num_str, .number_val = value };
            }

            if (std::isalpha(static_cast<unsigned char>(character)) || character == '_') {
                while (cursor < source_string.size() && (std::isalnum(static_cast<unsigned char>(source_string[cursor])) || source_string[cursor] == '_'))
                    ++cursor;

                const std::string_view identifier = source_string.substr(start, cursor - start);
                if (identifier == "const")
                    return { .kind = TokenKind::KwConst, .text = identifier };
                return { .kind = TokenKind::Identifier, .text = identifier };
            }

            switch (character) {
                case ';': return { .kind = TokenKind::Semicolon, .text = source_string.substr(start, 1) };
                case '+': return { .kind = TokenKind::Plus, .text = source_string.substr(start, 1) };
                case '-': return { .kind = TokenKind::Minus, .text = source_string.substr(start, 1) };
                case '*': return { .kind = TokenKind::Star, .text = source_string.substr(start, 1) };
                case '/': return { .kind = TokenKind::Slash, .text = source_string.substr(start, 1) };
                case '(': return { .kind = TokenKind::LParen, .text = source_string.substr(start, 1) };
                case ')': return { .kind = TokenKind::RParen, .text = source_string.substr(start, 1) };
                case '!': return match('=') ? Token{ .kind = TokenKind::BangEq, .text = source_string.substr(start, 2) }
                    : Token{ .kind = TokenKind::Bang, .text = source_string.substr(start, 1) };
                case '=': return match('=') ? Token{ .kind = TokenKind::EqEq, .text = source_string.substr(start, 2) }
                    : Token{ .kind = TokenKind::Equal, .text = source_string.substr(start, 1) };
                case '<': return match('=') ? Token{ .kind = TokenKind::LtEq, .text = source_string.substr(start, 2) }
                    : Token{ .kind = TokenKind::Lt, .text = source_string.substr(start, 1) };
                case '>': return match('=') ? Token{ .kind = TokenKind::GtEq, .text = source_string.substr(start, 2) }
                    : Token{ .kind = TokenKind::Gt, .text = source_string.substr(start, 1) };
                case '&':
                    if (match('&'))
                        return { .kind = TokenKind::AmpAmp, .text = source_string.substr(start, 2) };
                    break;
                case '|':
                    if (match('|'))
                        return { .kind = TokenKind::PipePipe, .text = source_string.substr(start, 2) };
                    break;
                default: throw std::runtime_error("Unexpected character at: " + std::string(source_string.substr(start, 1)));
            }

            return {};
        }

    #pragma endregion

};

}
