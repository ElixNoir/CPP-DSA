#pragma once

#include <iostream>

#include "Miscellaneous.hpp"

#define NDEBUG

#ifndef NDEBUG

namespace Debug {

    constexpr void assert(const bool expression, const char* errorMessage) noexcept {
        if (!expression) [[unlikely]] {
            std::cerr << errorMessage << " @ " << __FILE__ << ':' << __LINE__;
            std::abort();
        }
    }

}

#define assert(expression, errorMessage) Debug::assert((expression), errorMessage)

#else

#define assert(expression, errorMessage)

#endif