# How I write C++

## Header File Structure
All headers are intended to follow the following structure, whose purpose is to enable clear separation of features within a class, from simplest at top to most complex at bottom.

It is not necessary for every class to have every region, however it is good to have them in the example's order.

```cpp
#pragma once

#pragma region Dependencies

// <insert inclusions here>

#pragma endregion

// Optionally, a namespace here.

class Example {
public:

#pragma region Definitions
    // Because the definitions are commonly used by the class itself,
    // they are at the top of the class definition.
#pragma endregion

protected:

#pragma region Properties
    // Typically, properties are not exposed directly for safety
    // reasons.  I believe they should be near the top so finding
    // them is easy enough.
#pragma endregion

#pragma region Methods
    // There is often many internal methods which are not meant for
    // the traditional, safe usage of a class.
#pragma endregion

public:

#pragma region Constructor(s)
    // Any and all constructors go here.  This may also include
    // normal static methods.
#pragma endregion

#pragma region Destructor(s)
    // Any and all destructors go here.  This may also include
    // normal methods.
#pragma endregion

#pragma region Methods
    // Any and all other methods go here.

#pragma region Checks
    // Any methods that return a boolean & which describe the class
    // or object in some way go here.  Examples of this are
    // "is_empty()", "has_size(size)", and "contains(something)".
#pragma endregion

#pragma region Getters
    // Getters are for getting properties.  They are expected to be
    // either named explicitly or for a particular operation, such as
    // "get_capacity()", "value_at(index)", and "next_of(index)".
#pragma endregion

#pragma region Setters
    // Setters are for setting properties.  They are expected to be
    // either named explicitly or for a particular operation, such as
    // "set_capacity()" and "maximize()"-ing a window.
#pragma endregion

#pragma region Operators
    // Conversions (i.e., "operator int()"), accessors (i.e.,
    // "operator[](index)", output streaming, and likewise, all go
    // here.
#pragma endregion

#pragma region Iterators
    // C++/custom iterators go here.
#pragma endregion

#pragma region Traversal
    // Any callback-based iteration methods go here, such as
    // "all(callback)" or "post_order(predicate)".
#pragma endregion

    // All other methods go here.  They may share regions.

#pragma endregion

};

// If a namespace is still open, close it here.
```

## Blocks
- All conditions which need only one line in their bodies should never have opening and closing braces ('{' and '}') unless specifically forced by the compiler such as with `if consteval`.
- If a condition expression does not fit on the screen, make it fit on the screen.

## Functions
- `lowercase_snake`.
- All functions that can be `const`, should be `const`.
- All functions that can be `constexpr`, should be `constexpr`, unless it is actually true in every case that it never is constant evaluated.
- All functions that can be `noexcept`, should be `noexcept`, even if it requires some type gymnastics to make it correct.
- All functions which return anything should be `[[nodiscard]]`.  If the thing a function returns is a reference, it should always have a `const` variant.
- If it overflows the screen, make it fit.  Similarly, if `noexcept` with a qualifier or `requires` with its mandatory qualifier is used, it must be on its own line.
- `\n) /*const and stuff...*/ {` is the only sane way to end the parameter capture part of a multi-line function signature.

Some examples:
```cpp
[[nodiscard]] constexpr bool is_empty() const noexcept {}

[[nodiscard]] constexpr /*const*/ T& get(size_t index) /*const*/ noexcept {}

void mutate_something(
    size_t index,
    SomeExtraneouslyEnormousTypeName value
) const noexcept
    requires is_really_cool_v<SomeExtraneouslyEnormousTypeName>
{
    //...
}
```

## Variables
- `lowercase_snake` for properties.
- `camelCase` for nested variables.
- `PascalCase` for types.
- `UPPERCASE_SNAKE` for template arguments.
- `UPPERCASE_SNAKE_` for redeclared template arguments.
- All variables that shouldn't be `constexpr` but can be `const`, should be `const`, unless doing so requires an unnecessary lambda in initialization such as with different initial values upon constant evaluation.
- **ANY** function whose result is used more than one time in an operation should have that result stored in a constant variable.  This is just good practice and handles even future mishaps.  Likewise, all results of expensive operations should be stored for reuse.
- Variables should always be as close to their site(s) of usage as possible.  If a variable is only used once, it probably does not need to exist.
- Variables should rarely be named in extremely terse ways (i.e., 'a', 'b', 'dst', 'src') because it is not always easy for the reader to understand the purpose of something just by looking at a name.  If it happens to be something that isn't used outside a loop counter, an underscore ('_') is acceptable, but otherwise 'i' is the go-to for when it is not used as an "index".

## Namespaces
- Namespaces should have nested namespaces such as "concepts" or "traits" where applicable.  This is a clean separation.
