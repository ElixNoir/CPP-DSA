#pragma once

#include <concepts>

#include "General/Reflection.hpp"
#include "../../Utilities/Traits.hpp"

namespace DSA {

    template <size_t CAPACITY>
    class TypeRegistry {
    public:

        using INDEX = smallest_uint_t<CAPACITY>;

    protected:

        Reflection types[CAPACITY]{};
        INDEX size = 0;

    public:

        template <typename T>
        [[nodiscard]] constexpr INDEX add() const noexcept {
            const INDEX index = size;
            types[index] = ReflectionOf<T>();
            return index;
        }

        [[nodiscard]] constexpr INDEX get_size() const noexcept {
            return size;
        }

    };

}