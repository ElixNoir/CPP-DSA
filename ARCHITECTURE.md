**TIP:** Enable "Soft wrap" in this GitHub viewer to avoid text going off the side.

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
