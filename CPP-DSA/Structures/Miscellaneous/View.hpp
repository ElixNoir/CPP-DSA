#pragma once

#include "Memory/hash.hpp"

namespace DSA {

	template <typename T>
	struct View {

		T* data = nullptr;

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash(*data);
		}

	};

	/*
	template <typename T, concepts::InputIterator<T> ITERATOR = T*, std::unsigned_integral INDEX = uint32_t>
	struct DynamicListView {

		ITERATOR data = nullptr;
		INDEX count = 0;

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash_pointer(data, data + count);
		}

	};

	template <typename T, size_t COUNT_, concepts::InputIterator<T> ITERATOR = T*>
	struct StaticListView {

		ITERATOR data = nullptr;
		constexpr static size_t count = COUNT_;

		[[nodiscard]] constexpr auto hash() const noexcept {
			return Algorithms::hash_pointer(data, data + count);
		}

	};
	*/

}