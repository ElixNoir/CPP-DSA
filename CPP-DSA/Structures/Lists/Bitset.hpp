#pragma once

#include "Miscellaneous/Bitmask.hpp"
#include "../General/Container.hpp"

#include <cstddef>
#include <iterator>

namespace DSA {

	/// @brief Stores and searches a packed sequence of bits using a container storage policy.
	template <concepts::ContainerPolicy CONTAINER_POLICY, std::unsigned_integral T_ = uintmax_t>
	class Bitset : public CONTAINER_POLICY::template STRUCTURE<Bitmask<T_>> {
	public:

#pragma region Definitions

		using Base = CONTAINER_POLICY::template STRUCTURE<Bitmask<T_>>;
		using typename Base::INDEX;
		using typename Base::T;

		using BitIndex = promoted_t<INDEX>;

		constexpr static T_ bit_count = Bitmask<T_>::bit_count;
		constexpr static T_ bit_shift = Bitmask<T_>::bit_shift;

#pragma endregion

#pragma region Constructors & Destructors

		using Base::Base;

#pragma endregion

#pragma region Methods

#pragma region Getters

		[[nodiscard]] constexpr T& get_bitmask_from_bitIndex(const BitIndex bitIndex) noexcept {
			return Base::get(index_from_bitIndex());
		}

		[[nodiscard]] constexpr const T& get_bitmask_from_bitIndex(const BitIndex bitIndex) const noexcept {
			return Base::get(index_from_bitIndex());
		}

		[[nodiscard]] constexpr T_ get_bit_at(const BitIndex bitIndex) const noexcept {
			return get_bitmask_from_bitIndex(bitIndex).get(bitIndex & (bit_count - 1));
		}

		[[nodiscard]] constexpr static BitIndex bitIndex_from_index(const INDEX index) noexcept {
			return index << bit_shift;
		}

		[[nodiscard]] constexpr static INDEX index_from_bitIndex(const BitIndex bitIndex) noexcept {
			return bitIndex >> bit_shift;
		}

#pragma endregion

#pragma region Find

		template <Direction DIRECTION = Direction::Forward, bool ONES>
		[[nodiscard]] constexpr BitIndex find_bit(const INDEX begin = 0) const noexcept {
			return find_bit<DIRECTION, ONES>(begin, Base::get_capacity());
		}

		template <Direction DIRECTION = Direction::Forward, bool ONES>
		[[nodiscard]] constexpr BitIndex find_bit(INDEX begin, INDEX end) const noexcept {
			int bitOffset;
			if constexpr (DIRECTION == Direction::Forward) {
				while (begin < end) {
					const T& mask = Base::get(begin);
					if constexpr (ONES)
						bitOffset = mask.index_of_trailing_one();
					else
						bitOffset = mask.index_of_trailing_zero();
					if (bitOffset != bit_count)
						return (begin << bit_shift) + bitOffset;
					++begin;
				}
			}
			else {
				while (begin < end) {
					const T& mask = Base::get(--end);
					if constexpr (ONES)
						bitOffset = mask.index_of_leading_one();
					else
						bitOffset = mask.index_of_leading_zero();
					if (bitOffset != 0)
						return (end << bit_shift) + bitOffset - 1;
				}
			}

			return end << bit_shift;
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_first_bit() const noexcept {
			return find_first_bit_at_or_after<ONES>(0, Base::get_capacity());
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_first_bit_at_or_after(const BitIndex bitBegin) const noexcept {
			return find_first_bit_at_or_after<ONES>(bitBegin, Base::get_capacity());
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_first_bit_at_or_after(const BitIndex bitBegin, const INDEX end) const noexcept {
			require(bitBegin < (static_cast<BitIndex>(end) << bit_shift));

			const INDEX begin = bitBegin >> bit_shift;
			const T_ initialOffset = bitBegin & (bit_count - 1);
			const T& bitmask = Base::get(begin);
			int bitOffset;
			if constexpr (ONES)
				bitOffset = bitmask.index_of_trailing_one_at_or_after(initialOffset);
			else
				bitOffset = bitmask.index_of_trailing_zero_at_or_after(initialOffset);

			if (bitOffset != bit_count)
				return (begin << bit_shift) + bitOffset;

			return find_bit<Direction::Forward, ONES>(begin + 1, end);
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_first_bit_after(const BitIndex bitBegin) const noexcept {
			return find_first_bit_at_or_after<ONES>(bitBegin + 1);
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_last_bit() const noexcept {
			return find_bit<Direction::Backward, ONES>(0, Base::get_capacity());
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_last_bit_at_or_before(const BitIndex bitEnd) const noexcept {
			return find_last_bit_at_or_before<ONES>(0, bitEnd);
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_last_bit_at_or_before(const INDEX begin, const BitIndex bitEnd) const noexcept {
			require(bitEnd < (static_cast<BitIndex>(Base::get_capacity()) << bit_shift));

			const INDEX end = bitEnd >> bit_shift;
			const T_ initialOffset = bitEnd & (bit_count - 1);
			const T& bitmask = Base::get(end);
			int bitOffset;
			if constexpr (ONES)
				bitOffset = bitmask.index_of_leading_one_at_or_after(initialOffset);
			else
				bitOffset = bitmask.index_of_leading_zero_at_or_after(initialOffset);
			if (bitOffset != 0)
				return (end << bit_shift) + bitOffset - 1;

			return find_bit<Direction::Backward, ONES>(begin, end);
		}

		template <bool ONES>
		[[nodiscard]] constexpr BitIndex find_last_bit_before(const BitIndex bitEnd) const noexcept {
			return find_last_bit_at_or_before<ONES>(bitEnd - 1);
		}

#pragma endregion

#pragma region Setters

		constexpr void reset_bit_at(const BitIndex bitIndex) noexcept {
			get_bitmask_from_bitIndex(bitIndex).reset(bitIndex & (bit_count - 1));
		}

		constexpr void set_bit_at(const BitIndex bitIndex) noexcept {
			get_bitmask_from_bitIndex(bitIndex).set(bitIndex & (bit_count - 1));
		}

#pragma endregion

#pragma region Iteration

		template <std::unsigned_integral INDEX, bool ONES, std::unsigned_integral MASK_WORD = uintmax_t>
		class BitsetIterator {
		public:

			using MASK = Bitmask<MASK_WORD>;

			#pragma region C++ Iterator Traits

			using iterator_category = std::forward_iterator_tag;
			using iterator_concept = std::forward_iterator_tag;
			using difference_type = std::ptrdiff_t;
			using pointer = void;
			using reference = INDEX;
			using value_type = INDEX;

			#pragma endregion

		protected:

#pragma region Properties

			const MASK* address = nullptr;
			INDEX mask = 0;
			INDEX bit = 0;
			INDEX maskCount = 0;

#pragma endregion

#pragma region Methods

			constexpr void seek() noexcept {
				while (mask < maskCount) {
					if (bit >= MASK::bit_count) {
						++mask;
						bit = 0;
						continue;
					}

					int found;
					if constexpr (ONES)
						found = address[mask].index_of_trailing_one_at_or_after(bit);
					else
						found = address[mask].index_of_trailing_zero_at_or_after(bit);

					if (found != MASK::bit_count) {
						bit = static_cast<INDEX>(found);
						return;
					}

					++mask;
					bit = 0;
				}

				// End sentinel.
				mask = maskCount;
				bit = MASK::bit_count;
			}

#pragma endregion

		public:

#pragma region Constructors & Destructors

			constexpr BitsetIterator() = default;

			constexpr BitsetIterator(
				const MASK* address,
				INDEX maskCount,
				const bool end
			) noexcept :
				address(address),
				maskCount(maskCount)
			{
				if (!end) {
					seek();
				} else {
					mask = maskCount;
					bit = MASK::bit_count;
				}
			}

#pragma endregion

			#pragma region Operators

			[[nodiscard]] constexpr INDEX operator*() const noexcept {
				return mask * MASK::bit_count + bit;
			}

			constexpr BitsetIterator& operator++() noexcept {
				require(mask < maskCount);
				++bit;
				seek();
				return *this;
			}

			constexpr BitsetIterator operator++(int) noexcept {
				auto copy = *this;
				++*this;
				return copy;
			}

			[[nodiscard]] constexpr bool operator==(
				const BitsetIterator& other
				) const noexcept {
				return address == other.address
					&& mask == other.mask
					&& bit == other.bit;
			}

			[[nodiscard]] constexpr bool operator!=(
				const BitsetIterator& other
				) const noexcept {
				return !(*this == other);
			}

			#pragma endregion

		};

		template <bool ONES>
		[[nodiscard]] constexpr auto begin() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return BitsetIterator<INDEX, ONES, T_>(Base::get_data(), capacity, false);
		}

		template <bool ONES>
		[[nodiscard]] constexpr auto end() const noexcept {
			const INDEX capacity = Base::get_capacity();
			return BitsetIterator<INDEX, ONES, T_>(Base::get_data(), capacity, true);
		}

		[[nodiscard]] constexpr auto ones() const noexcept {
			struct Proxy {
				const Bitset* self;

				auto begin() const noexcept { return self->begin<true>(); }
				auto end() const noexcept { return self->end<true>(); }
			};
			return Proxy{ this };
		}

		[[nodiscard]] constexpr auto zeros() const noexcept {
			struct Proxy {
				const Bitset* self;

				auto begin() const noexcept { return self->begin<false>(); }
				auto end() const noexcept { return self->end<false>(); }
			};
			return Proxy{ this };
		}

#pragma endregion

		[[nodiscard]] static bool run_tests()
			requires requires { { T{ T_{} } } -> std::same_as<T>; }
		{
			Bitset bitset(2, T{ T_{} });
			constexpr BitIndex first = 2;
			constexpr BitIndex second = bit_count + 3;
			bitset.set_bit_at(first);
			bitset.set_bit_at(second);
			if (bitset.get_bit_at(first) == 0 || bitset.get_bit_at(second) == 0
				|| bitset.find_first_bit<true>() != first
				|| bitset.find_last_bit<true>() != second
				|| bitset.find_first_bit_at_or_after<true>(first + 1) != second
				|| bitset.find_last_bit_at_or_before<true>(second) != second)
				return false;

			INDEX oneCount = 0;
			for ([[maybe_unused]] const INDEX bit : bitset.ones())
				++oneCount;
			if (oneCount != 2)
				return false;

			bitset.reset_bit_at(first);
			bitset.get_bitmask_from_bitIndex(second).flip(3);
			if (bitset.get_bit_at(first) != 0 || bitset.get_bit_at(second) != 0)
				return false;

			if constexpr (Base::is_dynamic) {
				bitset.reserve(4);
				bitset.resize(3);
				bitset.shrink(2);
				if (bitset.get_capacity() != 2)
					return false;
			}
			return true;
		}

#pragma endregion

	};

}