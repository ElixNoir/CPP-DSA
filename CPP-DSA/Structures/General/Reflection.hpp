#pragma once

#include <concepts>
#include <cstddef>
#include <memory>

namespace DSA {

    namespace concepts {

        template <typename T>
        concept BasicReflection = requires(T t) {

            { t.alignment } -> std::unsigned_integral;
            { t.size } -> std::unsigned_integral;

        };

        template <typename T>
        concept CopyConstructibleReflection = requires(T t) {

            { t.copy_construct_at } -> std::same_as<void (*&)(void*, void*)>;

        };

        template <typename T>
        concept DefaultConstructibleReflection = requires(T t) {

            { t.default_construct_at } -> std::same_as<void (*&)(void*)>;

        };

        template <typename T>
        concept MoveConstructibleReflection = requires(T t) {

            { t.move_construct_at } -> std::same_as<void (*&)(void*, void*)>;

        };

        template <typename T>
        concept DestructibleReflection = requires(T t) {

            { t.destroy_at } -> std::same_as<void (*&)(void*)>;

        };

        template <typename T>
        concept Reflection = CopyConstructibleReflection<T>
            && DefaultConstructibleReflection<T>
            && MoveConstructibleReflection<T>
            && DestructibleReflection<T>;

    }


#pragma region Basic Reflection

    struct BasicReflection {

        std::size_t alignment = 1, size = 0;

    };

    template <typename T>
    struct BasicReflectionOf : BasicReflection {

        constexpr BasicReflectionOf() noexcept
            : BasicReflection{ .alignment = alignof(T), .size = sizeof(T) } {}

    };

#pragma endregion

#pragma region Copy Constructible Reflection

    struct CopyConstructibleReflection {

        void (*copy_construct_at)(void*, const void*) = nullptr;

    };

    template <typename T>
        requires std::is_copy_constructible_v<T>
    struct CopyConstructibleReflectionOf : CopyConstructibleReflection {

        constexpr CopyConstructibleReflectionOf() noexcept
            : CopyConstructibleReflection{
                .copy_construct_at = [](void* destination, const void* source) {
                    std::construct_at(
                        static_cast<T*>(destination),
                        *static_cast<const T*>(source)
                    );
                }
            } {}

    };

#pragma endregion

#pragma region Default Constructible Reflection

    struct DefaultConstructibleReflection {

        void (*default_construct_at)(void*) = nullptr;

    };

    template <typename T>
        requires std::is_default_constructible_v<T>
    struct DefaultConstructibleReflectionOf : DefaultConstructibleReflection {

        constexpr DefaultConstructibleReflectionOf() noexcept
            : DefaultConstructibleReflection{
                .default_construct_at = [](void* destination) {
                    std::construct_at(static_cast<T*>(destination));
                }
            } {}

    };

#pragma endregion

#pragma region Move Constructible Reflection

    struct MoveConstructibleReflection {

        void (*move_construct_at)(void*, void*) = nullptr;

    };

    template <typename T>
        requires std::is_move_constructible_v<T>
    struct MoveConstructibleReflectionOf : MoveConstructibleReflection {

        constexpr MoveConstructibleReflectionOf() noexcept
            : MoveConstructibleReflection{
                .move_construct_at = [](void* destination, void* source) {
                    std::construct_at(
                        static_cast<T*>(destination),
                        std::move(*static_cast<T*>(source))
                    );
                }
            } {}

    };

#pragma endregion

#pragma region Destructible Reflection

    struct DestructibleReflection {

        void (*destroy_at)(void*) = nullptr;

    };

    template <typename T>
        requires std::is_destructible_v<T>
    struct DestructibleReflectionOf : DestructibleReflection {

        constexpr DestructibleReflectionOf() noexcept
            : DestructibleReflection{
                .destroy_at = [](void* address) {
                    std::destroy_at(static_cast<T*>(address));
                }
            } {}

    };

#pragma endregion

    struct Reflection : BasicReflection,
        CopyConstructibleReflection,
        DefaultConstructibleReflection,
        MoveConstructibleReflection,
        DestructibleReflection
    {};

    template <typename T>
    struct ReflectionOf :
        BasicReflectionOf<T>,
        std::conditional_t<
            std::is_copy_constructible_v<T>,
            CopyConstructibleReflectionOf<T>,
            CopyConstructibleReflection
        >,
        std::conditional_t<
            std::is_default_constructible_v<T>,
            DefaultConstructibleReflectionOf<T>,
            DefaultConstructibleReflection
        >,
        std::conditional_t<
            std::is_move_constructible_v<T>,
            MoveConstructibleReflectionOf<T>,
            MoveConstructibleReflection
        >,
        std::conditional_t<
            std::is_destructible_v<T>,
            DestructibleReflectionOf<T>,
            DestructibleReflection
        > {

    };

}