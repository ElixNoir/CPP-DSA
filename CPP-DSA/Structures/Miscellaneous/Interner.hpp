#pragma once

#include "General/KeyValuePair.hpp"
#include "Lists/Stack.hpp"
#include "Maps/Hashmap.hpp"

/* TODO
namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T = char>
	class Interner {
	public:

#pragma region Definitions

		using INDEX = CONTAINER_POLICY::INDEX;

#pragma endregion

	protected:

#pragma region Properties

		Stack<CONTAINER_POLICY, T> stack;
		Hashmap<CONTAINER_POLICY, KeyValuePair<T*, uint32_t>> map;

#pragma endregion

	public:

#pragma region Methods

		[[nodiscard]] constexpr INDEX intern(const T& value) {
			INDEX index = map.find({ value });
			if (index != map.invalid_index)
				return index;

			index = stack.get_size();
			stack.push(value);
			map.insert({ &value, index });
			return index;
		}

		[[nodiscard]] constexpr INDEX intern(T&& value) {

		}

		[[nodiscard]] constexpr INDEX intern(T* data, const INDEX count) {
			INDEX index = map.find({ data });
			if (index != map.invalid_index)
				return index;

			index = stack.get_size();
			stack.push_many(data, count);
			return index;
		}

#pragma endregion

	};

}
*/