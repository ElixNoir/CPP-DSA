#pragma once

#include <utility>

template <typename Owner, typename Signature>
class StateMethod;

template <typename Owner, typename Ret, typename... Args>
class StateMethod<Owner, Ret(Args...)> {
public:

    using Thunk = Ret (*)(Owner*, Args...);

protected:

    Thunk thunk_ = nullptr;

public:

    constexpr StateMethod() noexcept = default;

#pragma region Methods

    // Compile-time binding: generates a lightweight static thunk
    template <auto MemberFn>
    constexpr void set() noexcept {
        thunk_ = [](Owner* self, Args... args) -> Ret {
            return (self->*MemberFn)(std::forward<Args>(args)...);
        };
    }

    constexpr Ret call(Owner* self, Args... args) const {
        return thunk_(self, std::forward<Args>(args)...);
    }

#pragma endregion

};