#pragma once

#include "../Miscellaneous/Bitmask.hpp"
#include "../General/Collection.hpp"
#include "../../Algorithms/Memory/hash.hpp"
#include "../../Algorithms/Math/MathConstants.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace DSA {

	/**
	 * @brief A probabilistic set membership structure with configurable false-positive probability.
	 *
	 * @tparam CONTAINER_POLICY Storage policy used for the bit array.
	 * @tparam KEY Key type whose hash is used to set and test buckets.
	 */
	template <concepts::ContainerPolicy CONTAINER_POLICY, typename KEY>
	class BloomFilter : public Collection<CONTAINER_POLICY, Bitmask<>> { // TODO
	public:

#pragma region Definitions

		using Base = Collection<CONTAINER_POLICY, Bitmask<>>;
		using typename Base::INDEX;
		using typename Base::T;

		constexpr static auto bit_count = T::bit_count;
		constexpr static auto bit_shift = T::bit_shift;

#pragma endregion

	protected:

#pragma region Properties

		INDEX bucket_count = 0;
		INDEX hash_count = 0;

		T* data = nullptr;

#pragma endregion

#pragma region Methods

		[[nodiscard]] constexpr static INDEX calculate_bucket_count(const size_t initialCapacity, const double falsePositiveProbability) noexcept {
			if (initialCapacity == 0 || falsePositiveProbability <= 0 || falsePositiveProbability >= 1)
				return 1;
			const double estimate = std::ceil(-static_cast<double>(initialCapacity) * std::log(falsePositiveProbability)
											   / Constants::squared_natural_logarithm_of_2);
			return static_cast<INDEX>(std::max(1.0, std::min(estimate, static_cast<double>(std::numeric_limits<INDEX>::max()))));
		}

		[[nodiscard]] constexpr static INDEX calculate_hash_count(const size_t initialCapacity, const INDEX bucketCount) noexcept {
			if (initialCapacity == 0)
				return 1;
			const double estimate = std::round(static_cast<double>(bucketCount) * Constants::natural_logarithm_of_2 / static_cast<double>(initialCapacity));
			return static_cast<INDEX>(std::max(1.0, std::min(estimate, static_cast<double>(std::numeric_limits<INDEX>::max()))));
		}

		[[nodiscard]] constexpr uintmax_t hash_again(const uintmax_t hash) const noexcept {
			uintmax_t result = hash ^ 0x9e3779b97f4a7c15ULL;

			result ^= result >> 30;
			result *= 0xbf58476d1ce4e5b9ULL;
			result ^= result >> 27;
			result *= 0x94d049bb133111ebULL;
			result ^= result >> 31;

			return result | 1;
		}

		constexpr void hashes(INDEX* const destination, const KEY& key) const
			noexcept (noexcept(Algorithms::hash(key))) {
			const uintmax_t hash1 = Algorithms::hash(key);
			const uintmax_t hash2 = hash_again(hash1);
			for (size_t index = 0; index < hash_count; ++index)
				destination[index] = (hash1 + index * hash2) % bucket_count;
		}

		constexpr void hashes_power_of_2(INDEX* const destination, const KEY& key) const
			noexcept (noexcept(Algorithms::hash(key))) {
			const uintmax_t hash1 = Algorithms::hash(key);
			const uintmax_t hash2 = hash_again(hash1);
			for (size_t index = 0; index < hash_count; ++index)
				destination[index] = (hash1 + index * hash2) & (bucket_count - 1);
		}

		[[nodiscard]] constexpr static INDEX storage_count(const INDEX bucketCount) noexcept {
			return bucketCount / bit_count + (bucketCount % bit_count != 0);
		}

#pragma endregion

	public:

#pragma region Constructors & Destructors

		constexpr BloomFilter(const size_t initialCapacity, const double falsePositiveProbability)
			noexcept (concepts::NothrowResizableStorage<Base>)
		: Base(storage_count(calculate_bucket_count(initialCapacity, falsePositiveProbability))),
			bucket_count(calculate_bucket_count(initialCapacity, falsePositiveProbability)),
			hash_count(calculate_hash_count(initialCapacity, bucket_count)), data(Base::get_data())
		{
			require(initialCapacity > 0);
			require(falsePositiveProbability > 0 && falsePositiveProbability < 1);
			Base::zero();
		}

#pragma endregion

#pragma region Methods

#pragma region Add & Contains

		/// @brief Adds @p key to the filter.
		constexpr void add(const KEY& key) noexcept (noexcept(Algorithms::hash(key))) {
			const uintmax_t hash1 = Algorithms::hash(key);
			const uintmax_t hash2 = hash_again(hash1);

			for (size_t index = 0; index < hash_count; ++index) {
				const size_t bucket = (hash1 + index * hash2) % bucket_count;
				data[bucket >> bit_shift].set(bucket & (bit_count - 1));
			}

			++Base::size;
		}

		/// @brief Tests whether @p key may have been added to the filter.
		[[nodiscard]] constexpr bool contains(const KEY& key) const noexcept (noexcept(Algorithms::hash(key))) {
			const uintmax_t hash1 = Algorithms::hash(key);
			const uintmax_t hash2 = hash_again(hash1);

			for (size_t index = 0; index < hash_count; ++index) {
				const size_t bucket = (hash1 + index * hash2) % bucket_count;
				if (data[bucket >> bit_shift].get(bucket & (bit_count - 1)) == 0)
					return false;
			}

			return true;
		}

		// add_many
		// contains_all
		// get_load_factor
		// get_false_positive_probability

#pragma endregion

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (requires { KEY{ 1 }; { Algorithms::hash(KEY{ 1 }) } -> std::convertible_to<uintmax_t>; })
		{
			BloomFilter filter(32, 0.01);
			const INDEX initialSize = filter.get_size();
			filter.add(KEY{ 1 });
			filter.add(KEY{ 2 });
			if (filter.get_size() != initialSize + 2 || !filter.contains(KEY{ 1 }) || !filter.contains(KEY{ 2 }))
				return false;

			filter.add(KEY{ 1 });
			return filter.get_size() == initialSize + 3 && filter.contains(KEY{ 1 });
		}

#pragma endregion

#pragma endregion

	};

}