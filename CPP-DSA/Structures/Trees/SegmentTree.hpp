#pragma once

#include "../General/Collection.hpp"

#include <bit>
#include <functional>
#include <memory>
#include <utility>

namespace DSA {

	template <concepts::ContainerPolicy CONTAINER_POLICY, typename T, typename MERGE = std::plus<T>>
	class SegmentTree : public Collection<CONTAINER_POLICY, T> {
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, T>;
		using typename Base::INDEX;

#pragma endregion

	private:

#pragma region Properties

		const T identity;
		const size_t element_count;
		const size_t leaf_count;
		MERGE merge_operation;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr T merge(const T& left, const T& right) const
			noexcept(noexcept(std::invoke(merge_operation, left, right)))
		{
			return std::invoke(merge_operation, left, right);
		}

		[[nodiscard]] constexpr static size_t storage_size(const size_t count) noexcept {
			return std::bit_ceil(count == 0 ? size_t{1} : count) << 1;
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		SegmentTree(const T& newIdentity, const size_t count, MERGE operation = MERGE{})
		: Base(storage_size(count)), identity(newIdentity), element_count(count),
		  leaf_count(std::bit_ceil(count == 0 ? size_t{1} : count)), merge_operation(std::move(operation)) {
			T* const data = Base::get_data();
			const size_t size = storage_size(count);
			for (size_t index = 0; index < size; ++index) {
				std::construct_at(data + index, identity);
				Base::set_size(static_cast<INDEX>(index + 1));
			}
		}

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr T get_identity() const noexcept {
			return identity;
		}

#pragma endregion

#pragma region Mutation

		constexpr void update(size_t index, const T& value) {
			assert(index < element_count, "Segment-tree update index is outside the input range");

			index += leaf_count;

			T* const data = Base::get_data();
			data[index] = value;
			while (index > 1) {
				index >>= 1;
				data[index] = merge(data[index << 1], data[(index << 1) | 1]);
			}
		}

#pragma endregion

#pragma region Queries

		[[nodiscard]] constexpr T query(size_t left, size_t right) const {
			assert(left <= right && right < element_count, "Segment-tree query range is outside the input range");

			T resultLeft = identity;
			T resultRight = resultLeft;

			left += leaf_count;
			right += leaf_count + 1;

			const T* const data = Base::get_data();
			while (left < right) {
				if (left & 1)
					resultLeft = merge(resultLeft, data[left++]);

				if (right & 1)
					resultRight = merge(data[--right], resultRight);

				left >>= 1;
				right >>= 1;
			}

			return merge(resultLeft, resultRight);
		}

#pragma endregion

		/*
		Point accumulation
		Point assignment
		Range query
		Root aggregate query
		*/

		// Persistent/Sparse/Dual/Beats/2D/Lazy (?)

#pragma endregion

	};

}