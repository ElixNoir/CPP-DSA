#pragma once

#include <concepts>

namespace concepts {

    template <typename T>
    concept Named = requires {

        { T::name } -> std::convertible_to<const char*>;

    };

}

/// @brief Alternative to explicitly naming a class when defining it.
/// @details Adds @code constexpr static const char* name = #className;@endcode inside the class.
/// @pre Cannot overwrite another type of the same name.
#define NAMED_CLASS(className, ...) \
    class className __VA_OPT__(: __VA_ARGS__) { \
        constexpr static const char* name = #className;

/// @brief Alternative to explicitly naming a struct when defining it.
/// @details Adds @code constexpr static const char* name = #structName;@endcode inside the struct.
/// @pre Cannot overwrite another type of the same name.
#define NAMED_STRUCT(structName, ...) \
    struct structName __VA_OPT__(: __VA_ARGS__) { \
        constexpr static const char* name = #structName;