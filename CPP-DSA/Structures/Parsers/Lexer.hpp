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

        std::string_view src_;
        std::size_t pos_ = 0;

    #pragma endregion

    #pragma region Methods

        constexpr void skip_whitespace_and_comments() noexcept {
            while (pos_ < src_.size()) {
                if (std::isspace(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
                else if (pos_ + 1 < src_.size() && src_[pos_] == '/' && src_[pos_ + 1] == '/')
                    while (pos_ < src_.size() && src_[pos_] != '\n')
                        ++pos_;
                else
                    break;
            }
        }

        constexpr bool match(const char expected) noexcept {
            if (pos_ < src_.size() && src_[pos_] == expected) {
                ++pos_;
                return true;
            }

            return false;
        }

    #pragma endregion

        public:

    #pragma region Constructors

        explicit Lexer(const std::string_view src) : src_(src) {}

    #pragma endregion

    #pragma region Methods

        Token next() {
            skip_whitespace_and_comments();
            if (pos_ >= src_.size())
                return { .kind = TokenKind::End, .text = {} };

            const size_t start = pos_;
            const char c = src_[pos_++];

            if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
                while (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.'))
                    ++pos_;

                const std::string_view num_str = src_.substr(start, pos_ - start);
                double value = 0.0;
                if (std::from_chars(num_str.data(), num_str.data() + num_str.size(), value).ec != std::errc{})
                    throw std::runtime_error("Invalid number: " + std::string(num_str));
                return { .kind = TokenKind::Number, .text = num_str, .number_val = value };
            }

            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_'))
                    ++pos_;

                const std::string_view identifier = src_.substr(start, pos_ - start);
                if (identifier == "const")
                    return { .kind = TokenKind::KwConst, .text = identifier };
                return { .kind = TokenKind::Identifier, .text = identifier };
            }

            switch (c) {
                case ';': return { .kind = TokenKind::Semicolon, .text = src_.substr(start, 1) };
                case '+': return { .kind = TokenKind::Plus, .text = src_.substr(start, 1) };
                case '-': return { .kind = TokenKind::Minus, .text = src_.substr(start, 1) };
                case '*': return { .kind = TokenKind::Star, .text = src_.substr(start, 1) };
                case '/': return { .kind = TokenKind::Slash, .text = src_.substr(start, 1) };
                case '(': return { .kind = TokenKind::LParen, .text = src_.substr(start, 1) };
                case ')': return { .kind = TokenKind::RParen, .text = src_.substr(start, 1) };
                case '!': return match('=') ? Token{ .kind = TokenKind::BangEq, .text = src_.substr(start, 2) }
                                            : Token{ .kind = TokenKind::Bang, .text = src_.substr(start, 1) };
                case '=': return match('=') ? Token{ .kind = TokenKind::EqEq, .text = src_.substr(start, 2) }
                                            : Token{ .kind = TokenKind::Equal, .text = src_.substr(start, 1) };
                case '<': return match('=') ? Token{ .kind = TokenKind::LtEq, .text = src_.substr(start, 2) }
                                            : Token{ .kind = TokenKind::Lt, .text = src_.substr(start, 1) };
                case '>': return match('=') ? Token{ .kind = TokenKind::GtEq, .text = src_.substr(start, 2) }
                                            : Token{ .kind = TokenKind::Gt, .text = src_.substr(start, 1) };
                case '&':
                    if (match('&'))
                        return { .kind = TokenKind::AmpAmp, .text = src_.substr(start, 2) };
                    break;
                case '|':
                    if (match('|'))
                        return { .kind = TokenKind::PipePipe, .text = src_.substr(start, 2) };
                    break;
                default: throw std::runtime_error("Unexpected character at: " + std::string(src_.substr(start, 1)));
            }

            return {};
        }

    #pragma endregion

};

}
