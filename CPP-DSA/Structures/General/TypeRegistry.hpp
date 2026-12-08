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

#pragma region Properties

        Reflection types[CAPACITY]{};
        INDEX size = 0;

#pragma endregion

    public:

#pragma region Methods

        [[nodiscard]] constexpr INDEX get_size() const noexcept {
            return size;
        }

        template <typename T>
        [[nodiscard]] constexpr INDEX add() noexcept {
            const INDEX index = size++;
            types[index] = ReflectionOf<T>();
            return index;
        }

#pragma endregion

    };

}