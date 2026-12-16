#pragma once

#include <cstdlib>
#include <iostream>

#include "Named.hpp"

#pragma region Compile-time Debugging

#define expect(expression) static_assert((expression), #expression)

#define ASSERT_COPY_ASSIGNABLE(T) static_assert(std::is_copy_assignable_v<T>, #T " is not copy-assignable.")
#define ASSERT_COPY_CONSTRUCTIBLE(T) static_assert(std::is_copy_constructible_v<T>, #T " is not copy-constructible.")
#define ASSERT_MOVE_ASSIGNABLE(T) static_assert(std::is_move_assignable_v<T>, #T " is not move-assignable.")
#define ASSERT_MOVE_CONSTRUCTIBLE(T) static_assert(std::is_move_constructible_v<T>, #T " is not move-constructible.")

#pragma endregion

#pragma region Runtime Debugging
#ifndef NDEBUG

namespace RuntimeDebugging {

    constexpr void assert(const bool expression, const char* errorMessage) noexcept {
        if (!expression) [[unlikely]] {
            std::cerr << errorMessage << " @ " << __FILE__ << ':' << __LINE__ << '\n';
            std::abort();
        }
    }

    constexpr void require(const bool expression, const char* errorMessage, const char* fileName, const int line) noexcept {
        if (!expression) [[unlikely]] {
            std::cerr << "required: " << errorMessage << " @ " << fileName << ':' << line << '\n';
            std::abort();
        }
    }

}

#define assert(expression, errorMessage) RuntimeDebugging::assert((expression), errorMessage)
#define require(expression) RuntimeDebugging::require((expression), #expression, __FILE__, __LINE__)

#else

#define assert(expression, errorMessage)
#define require(expression)

#endif
#pragma endregion