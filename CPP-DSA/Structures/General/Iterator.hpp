#pragma once

#include <iterator>

namespace DSA {

	namespace concepts {

		template<typename ITERATOR, typename T>
		concept InputIterator = std::input_iterator<ITERATOR>
		&& (std::convertible_to<std::iter_reference_t<ITERATOR>, T>
			|| std::same_as<std::iter_value_t<ITERATOR>, std::remove_cv_t<T>>);

		template<typename ITERATOR, typename T>
		concept OutputIterator = std::output_iterator<ITERATOR, T>;

	}

	template <typename T>
	constexpr static bool is_contiguous_iterator_v = std::contiguous_iterator<T>;

	template <typename>
	struct is_copy_iterator : std::true_type {};

	template <typename T>
	struct is_copy_iterator<std::move_iterator<T>> : std::false_type {};

	template <typename T>
	constexpr static bool is_copy_iterator_v = is_copy_iterator<T>::value;

	template <typename>
	struct is_move_iterator : std::false_type {};

	template <typename T>
	struct is_move_iterator<std::move_iterator<T>> : std::true_type {};

	template <typename T>
	constexpr static bool is_move_iterator_v = is_move_iterator<T>::value;

}