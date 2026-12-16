#pragma once

#include "SIMD.hpp"

#include <algorithm>

/*

struct i32x4 {
	using Lanes = std::array<int32_t, 4>;
	using T = SIMD128Storage<Lanes>::type;

	T data{};

	[[nodiscard]] static constexpr T make_lanes(const Lanes& lanes) noexcept {
		return std::bit_cast<T>(lanes);
	}
	[[nodiscard]] constexpr __m128i native() const noexcept { return std::bit_cast<__m128i>(data); }
	[[nodiscard]] static constexpr i32x4 from_native(const __m128i value) noexcept {
		i32x4 result;
		result.data = std::bit_cast<T>(value);
		return result;
	}

	[[nodiscard]] static constexpr int32_t wrapping_add(const int32_t lhs, const int32_t rhs) noexcept {
		return std::bit_cast<int32_t>(std::bit_cast<uint32_t>(lhs) + std::bit_cast<uint32_t>(rhs));
	}

	[[nodiscard]] static constexpr int32_t wrapping_sub(const int32_t lhs, const int32_t rhs) noexcept {
		return std::bit_cast<int32_t>(std::bit_cast<uint32_t>(lhs) - std::bit_cast<uint32_t>(rhs));
	}

	[[nodiscard]] static constexpr int32_t wrapping_mul(const int32_t lhs, const int32_t rhs) noexcept {
		return std::bit_cast<int32_t>(std::bit_cast<uint32_t>(lhs) * std::bit_cast<uint32_t>(rhs));
	}

	[[nodiscard]] static constexpr int32_t arithmetic_shift_right(const int32_t value, const unsigned count) noexcept {
		if (count >= 32)
			return value < 0 ? -1 : 0;
		if (count == 0)
			return value;

		uint32_t shifted = std::bit_cast<uint32_t>(value) >> count;
		if (value < 0)
			shifted |= ~uint32_t(0) << (32 - count);
		return std::bit_cast<int32_t>(shifted);
	}

	i32x4() noexcept = default;

	[[nodiscard]] constexpr explicit i32x4(const int32_t value) noexcept
		: data(make_lanes({ value, value, value, value })) {}

	[[nodiscard]] constexpr i32x4(const int32_t e0, const int32_t e1, const int32_t e2, const int32_t e3) noexcept
		: data(make_lanes({ e0, e1, e2, e3 })) {}

	[[nodiscard]] constexpr explicit i32x4(const Lanes& lanes) noexcept : data(make_lanes(lanes)) {}
	template <typename U = T>
	requires (sizeof(U) == 16 && !std::is_same_v<U, Lanes>)
	[[nodiscard]] constexpr explicit i32x4(const U value) noexcept : data(value) {}

	[[nodiscard]] static constexpr i32x4 load(const int32_t* source) noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_load_si128(reinterpret_cast<const __m128i*>(source)));
		else
			return i32x4(Lanes{ source[0], source[1], source[2], source[3] });
	}

	[[nodiscard]] static constexpr i32x4 loadu(const int32_t* source) noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_loadu_si128(reinterpret_cast<const __m128i*>(source)));
		else
			return i32x4(Lanes{ source[0], source[1], source[2], source[3] });
	}

	[[nodiscard]] constexpr Lanes to_array() const noexcept {
		return std::bit_cast<Lanes>(data);
	}

	[[nodiscard]] constexpr int32_t operator[](const std::size_t index) const noexcept {
		return to_array()[index];
	}

	[[nodiscard]] constexpr i32x4 add_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_add_epi32(native(), other.native()));
		else
			return i32x4(Lanes{ wrapping_add((*this)[0], other[0]), wrapping_add((*this)[1], other[1]),
				wrapping_add((*this)[2], other[2]), wrapping_add((*this)[3], other[3]) });
	}

	[[nodiscard]] constexpr i32x4 sub_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_sub_epi32(native(), other.native()));
		else
			return i32x4(Lanes{ wrapping_sub((*this)[0], other[0]), wrapping_sub((*this)[1], other[1]),
				wrapping_sub((*this)[2], other[2]), wrapping_sub((*this)[3], other[3]) });
	}

	[[nodiscard]] constexpr i32x4 mullo_epi32(const i32x4 other) const noexcept {
		return i32x4(Lanes{ wrapping_mul((*this)[0], other[0]), wrapping_mul((*this)[1], other[1]),
			wrapping_mul((*this)[2], other[2]), wrapping_mul((*this)[3], other[3]) });
	}
	[[nodiscard]] constexpr i32x4 mul_epu32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_mul_epu32(native(), other.native()));
		else {
			const std::array<uint64_t, 2> products{
				static_cast<uint64_t>(std::bit_cast<uint32_t>((*this)[0])) * std::bit_cast<uint32_t>(other[0]),
				static_cast<uint64_t>(std::bit_cast<uint32_t>((*this)[2])) * std::bit_cast<uint32_t>(other[2])
			};
			return i32x4(std::bit_cast<Lanes>(products));
		}
	}
	[[nodiscard]] constexpr i32x4 packs_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_packs_epi32(native(), other.native()));
		else {
			std::array<int16_t, 8> packed{};
			for (std::size_t i = 0; i < 4; ++i)
				packed[i] = static_cast<int16_t>(std::clamp((*this)[i], -32768, 32767));
			for (std::size_t i = 0; i < 4; ++i)
				packed[i + 4] = static_cast<int16_t>(std::clamp(other[i], -32768, 32767));
			return i32x4(std::bit_cast<Lanes>(packed));
		}
	}

	[[nodiscard]] constexpr i32x4 div_epi32(const i32x4 other) const noexcept {
		return i32x4(Lanes{ (*this)[0] / other[0], (*this)[1] / other[1],
			(*this)[2] / other[2], (*this)[3] / other[3] });
	}

	[[nodiscard]] constexpr i32x4 cmpeq_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_cmpeq_epi32(native(), other.native()));
		else
			return i32x4(Lanes{ (*this)[0] == other[0] ? -1 : 0, (*this)[1] == other[1] ? -1 : 0,
				(*this)[2] == other[2] ? -1 : 0, (*this)[3] == other[3] ? -1 : 0 });
	}

	[[nodiscard]] constexpr i32x4 cmpgt_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_cmpgt_epi32(native(), other.native()));
		else
			return i32x4(Lanes{ (*this)[0] > other[0] ? -1 : 0, (*this)[1] > other[1] ? -1 : 0,
				(*this)[2] > other[2] ? -1 : 0, (*this)[3] > other[3] ? -1 : 0 });
	}

	[[nodiscard]] constexpr i32x4 cmplt_epi32(const i32x4 other) const noexcept { return other.cmpgt_epi32(*this); }
	[[nodiscard]] constexpr i32x4 cmpge_epi32(const i32x4 other) const noexcept { return cmplt_epi32(other).andnot_si128(i32x4(-1)); }
	[[nodiscard]] constexpr i32x4 cmple_epi32(const i32x4 other) const noexcept { return cmpgt_epi32(other).andnot_si128(i32x4(-1)); }
	[[nodiscard]] constexpr i32x4 cmpneq_epi32(const i32x4 other) const noexcept { return cmpeq_epi32(other).andnot_si128(i32x4(-1)); }

	[[nodiscard]] constexpr i32x4 and_si128(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_and_si128(native(), other.native()));
		else return i32x4(Lanes{ (*this)[0] & other[0], (*this)[1] & other[1], (*this)[2] & other[2], (*this)[3] & other[3] });
	}
	[[nodiscard]] constexpr i32x4 andnot_si128(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_andnot_si128(native(), other.native()));
		else return i32x4(Lanes{ ~(*this)[0] & other[0], ~(*this)[1] & other[1], ~(*this)[2] & other[2], ~(*this)[3] & other[3] });
	}
	[[nodiscard]] constexpr i32x4 or_si128(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_or_si128(native(), other.native()));
		else return i32x4(Lanes{ (*this)[0] | other[0], (*this)[1] | other[1], (*this)[2] | other[2], (*this)[3] | other[3] });
	}
	[[nodiscard]] constexpr i32x4 xor_si128(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_xor_si128(native(), other.native()));
		else return i32x4(Lanes{ (*this)[0] ^ other[0], (*this)[1] ^ other[1], (*this)[2] ^ other[2], (*this)[3] ^ other[3] });
	}

	[[nodiscard]] constexpr i32x4 min_epi32(const i32x4 other) const noexcept {
		const i32x4 greater = cmpgt_epi32(other);
		return greater.and_si128(other).or_si128(greater.andnot_si128(*this));
	}
	[[nodiscard]] constexpr i32x4 max_epi32(const i32x4 other) const noexcept {
		const i32x4 greater = cmpgt_epi32(other);
		return greater.and_si128(*this).or_si128(greater.andnot_si128(other));
	}

	[[nodiscard]] constexpr i32x4 slli_epi32(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sll_epi32(native(), _mm_cvtsi32_si128(count >= 32 ? 32 : static_cast<int>(count))));
		else return i32x4(Lanes{ count < 32 ? std::bit_cast<int32_t>(std::bit_cast<uint32_t>((*this)[0]) << count) : 0,
			count < 32 ? std::bit_cast<int32_t>(std::bit_cast<uint32_t>((*this)[1]) << count) : 0,
			count < 32 ? std::bit_cast<int32_t>(std::bit_cast<uint32_t>((*this)[2]) << count) : 0,
			count < 32 ? std::bit_cast<int32_t>(std::bit_cast<uint32_t>((*this)[3]) << count) : 0 });
	}
	[[nodiscard]] constexpr i32x4 srli_epi32(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_srl_epi32(native(), _mm_cvtsi32_si128(count >= 32 ? 32 : static_cast<int>(count))));
		else return i32x4(Lanes{ count < 32 ? static_cast<int32_t>(std::bit_cast<uint32_t>((*this)[0]) >> count) : 0,
			count < 32 ? static_cast<int32_t>(std::bit_cast<uint32_t>((*this)[1]) >> count) : 0,
			count < 32 ? static_cast<int32_t>(std::bit_cast<uint32_t>((*this)[2]) >> count) : 0,
			count < 32 ? static_cast<int32_t>(std::bit_cast<uint32_t>((*this)[3]) >> count) : 0 });
	}
	[[nodiscard]] constexpr i32x4 srai_epi32(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sra_epi32(native(), _mm_cvtsi32_si128(count >= 32 ? 32 : static_cast<int>(count))));
		else return i32x4(Lanes{ arithmetic_shift_right((*this)[0], count), arithmetic_shift_right((*this)[1], count),
			arithmetic_shift_right((*this)[2], count), arithmetic_shift_right((*this)[3], count) });
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i32x4 slli_epi32() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_slli_epi32(native(), COUNT));
		else return slli_epi32(COUNT);
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i32x4 srli_epi32() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_srli_epi32(native(), COUNT));
		else return srli_epi32(COUNT);
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i32x4 srai_epi32() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_srai_epi32(native(), COUNT));
		else return srai_epi32(COUNT);
	}

	[[nodiscard]] constexpr i32x4 add_epi64(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_add_epi64(native(), other.native()));
		else {
			const auto lhs = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto rhs = std::bit_cast<std::array<uint64_t, 2>>(other.data);
			return i32x4(std::bit_cast<Lanes>(std::array<uint64_t, 2>{ lhs[0] + rhs[0], lhs[1] + rhs[1] }));
		}
	}
	[[nodiscard]] constexpr i32x4 sub_epi64(const i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return from_native(_mm_sub_epi64(native(), other.native()));
		else {
			const auto lhs = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto rhs = std::bit_cast<std::array<uint64_t, 2>>(other.data);
			return i32x4(std::bit_cast<Lanes>(std::array<uint64_t, 2>{ lhs[0] - rhs[0], lhs[1] - rhs[1] }));
		}
	}
	[[nodiscard]] constexpr i32x4 unpacklo_epi64(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpacklo_epi64(native(), other.native()));
		else return i32x4(std::bit_cast<Lanes>(std::array<uint64_t, 2>{
			std::bit_cast<std::array<uint64_t, 2>>(data)[0], std::bit_cast<std::array<uint64_t, 2>>(other.data)[0] }));
	}
	[[nodiscard]] constexpr i32x4 unpackhi_epi64(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpackhi_epi64(native(), other.native()));
		else return i32x4(std::bit_cast<Lanes>(std::array<uint64_t, 2>{
			std::bit_cast<std::array<uint64_t, 2>>(data)[1], std::bit_cast<std::array<uint64_t, 2>>(other.data)[1] }));
	}

	template <int CONTROL>
	[[nodiscard]] constexpr i32x4 shuffle_epi32() const noexcept {
		static_assert(CONTROL >= 0 && CONTROL <= 255);
		if constexpr (has_sse2) return from_native(_mm_shuffle_epi32(native(), CONTROL));
		else return i32x4(Lanes{ (*this)[(CONTROL) & 3], (*this)[(CONTROL >> 2) & 3],
			(*this)[(CONTROL >> 4) & 3], (*this)[(CONTROL >> 6) & 3] });
	}
	[[nodiscard]] constexpr i32x4 unpacklo_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpacklo_epi32(native(), other.native()));
		else return i32x4(Lanes{ (*this)[0], other[0], (*this)[1], other[1] });
	}
	[[nodiscard]] constexpr i32x4 unpackhi_epi32(const i32x4 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpackhi_epi32(native(), other.native()));
		else return i32x4(Lanes{ (*this)[2], other[2], (*this)[3], other[3] });
	}

	[[nodiscard]] constexpr int movemask_epi32() const noexcept {
		if constexpr (has_sse2) {
			const int mask = _mm_movemask_epi8(native());
			return ((mask >> 3) & 1) | ((mask >> 6) & 2) | ((mask >> 9) & 4) | ((mask >> 12) & 8);
		}
		else
			return (((*this)[0] < 0) ? 1 : 0) | (((*this)[1] < 0) ? 2 : 0)
				| (((*this)[2] < 0) ? 4 : 0) | (((*this)[3] < 0) ? 8 : 0);
	}

	constexpr void store(int32_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_store_si128(reinterpret_cast<__m128i*>(destination), native());
		else for (std::size_t i = 0; i < 4; ++i) destination[i] = (*this)[i];
	}
	constexpr void storeu(int32_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_storeu_si128(reinterpret_cast<__m128i*>(destination), native());
		else for (std::size_t i = 0; i < 4; ++i) destination[i] = (*this)[i];
	}
	constexpr void storel_epi64(int32_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_storel_epi64(reinterpret_cast<__m128i*>(destination), native());
		else { destination[0] = (*this)[0]; destination[1] = (*this)[1]; }
	}
	constexpr void stream_si128(int32_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_stream_si128(reinterpret_cast<__m128i*>(destination), native());
		else store(destination);
	}

	[[nodiscard]] constexpr uintmax_t hash() const noexcept {
		uintmax_t result = 14695981039346656037ull;
		for (const int32_t lane : to_array()) {
			uint32_t bits = std::bit_cast<uint32_t>(lane);
			for (unsigned byte = 0; byte < sizeof(bits); ++byte) {
				result = (result ^ static_cast<uint8_t>(bits)) * 1099511628211ull;
				bits >>= 8;
			}
		}
		return result;
	}
	constexpr void swap(i32x4& other) noexcept { const T temporary = data; data = other.data; other.data = temporary; }
	[[nodiscard]] explicit constexpr operator T() const noexcept { return data; }
	[[nodiscard]] constexpr i32x4 operator+(const i32x4 other) const noexcept { return add_epi32(other); }
	[[nodiscard]] constexpr i32x4 operator-(const i32x4 other) const noexcept { return sub_epi32(other); }
	[[nodiscard]] constexpr i32x4 operator*(const i32x4 other) const noexcept { return mullo_epi32(other); }
	[[nodiscard]] constexpr i32x4 operator/(const i32x4 other) const noexcept { return div_epi32(other); }

	friend std::ostream& operator<<(std::ostream& stream, const i32x4 value) {
		return stream << '{' << value[0] << ", " << value[1] << ", " << value[2] << ", " << value[3] << '}';
	}
};

#if 0
struct i32x4 { //! incomplete

	using T = std::conditional_t<has_sse2, __m128i, std::array<int32_t, 4>>;

	T data;

#pragma region Constructors & Destructors

	i32x4() noexcept = default;

	[[nodiscard]] constexpr explicit i32x4(const int32_t value) noexcept : data(_mm_set1_epi32(value)) {}

	[[nodiscard]] constexpr i32x4(const int32_t e0, const int32_t e1, const int32_t e2, const int32_t e3)
		noexcept : data(_mm_setr_epi32(e0, e1, e2, e3)) {}

	[[nodiscard]] constexpr explicit i32x4(T value) noexcept : data(value) {}

#pragma endregion

#pragma region Methods

#pragma region Arithmetic

	/// <summary>
	/// Add packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 add(i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return _mm_add_epi32(data, other);
		else
			return { data[0] + other[0], data[1] + other[1],
				data[2] + other[2], data[3] + other[3] };
	}

	/// <summary>
	/// Divide packed 32-bit integers in <code>this</code> by packed elements in <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 div(i32x4 other) const noexcept {
		if constexpr (has_sse2)
			return _mm_div_ps(data, other); //! incomplete
		else
			return { data[0] / other[0], data[1] / other[1], data[2] / other[2], data[3] / other[3] };
	}

	/// <summary>
	/// Multiply packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 mul(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_mul_epu32(data, other);
		else
			return { data[0] * other[0], data[1] * other[1], data[2] * other[2], data[3] * other[3] };
	}

	/// <summary>
	/// Subtract packed 32-bit integers in <code>other</code> from packed 32-bit integers in <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 sub(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_sub_epi32(data, other);
		else
			return { data[0] - other[0], data[1] - other[1], data[2] - other[2], data[3] - other[3] };
	}

#pragma endregion

#pragma region Comparison

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for equality.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpeq_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpeq_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] == other[0] ? set : 0,
				data[1] == other[1] ? set : 0,
				data[2] == other[2] ? set : 0,
				data[3] == other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for equality, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpeq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpeq_ss(data, other);
		else
			return { data[0] == other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for greater-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpge_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpge_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] >= other[0] ? set : 0,
				data[1] >= other[1] ? set : 0,
				data[2] >= other[2] ? set : 0,
				data[3] >= other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for greater-than-or-equal, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpge_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpge_ss(data, other);
		else
			return { data[0] >= other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for greater-than.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpgt_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpgt_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] > other[0] ? set : 0,
				data[1] > other[1] ? set : 0,
				data[2] > other[2] ? set : 0,
				data[3] > other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for greater-than, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpgt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpgt_ss(data, other);
		else
			return { data[0] > other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for less-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmple_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmple_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] <= other[0] ? set : 0,
				data[1] <= other[1] ? set : 0,
				data[2] <= other[2] ? set : 0,
				data[3] <= other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for less-than-or-equal, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmple_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmple_ss(data, other);
		else
			return { data[0] <= other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for less-than.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmplt_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmplt_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] < other[0] ? set : 0,
				data[1] < other[1] ? set : 0,
				data[2] < other[2] ? set : 0,
				data[3] < other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for less-than, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmplt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmplt_ss(data, other);
		else
			return { data[0] < other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for not-equal.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpneq_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpneq_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] != other[0] ? set : 0,
				data[1] != other[1] ? set : 0,
				data[2] != other[2] ? set : 0,
				data[3] != other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for not-equal, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpneq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpneq_ss(data, other);
		else
			return { data[0] != other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for not-greater-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnge_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnge_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] < other[0] ? set : 0,
				data[1] < other[1] ? set : 0,
				data[2] < other[2] ? set : 0,
				data[3] < other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for not-greater-than-or-equal, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnge_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnge_ss(data, other);
		else
			return { data[0] < other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for not-greater-than.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpngt_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpngt_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] <= other[0] ? set : 0,
				data[1] <= other[1] ? set : 0,
				data[2] <= other[2] ? set : 0,
				data[3] <= other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for not-greater-than, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpngt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpngt_ss(data, other);
		else
			return { data[0] <= other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for not-less-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnle_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnle_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] > other[0] ? set : 0,
				data[1] > other[1] ? set : 0,
				data[2] > other[2] ? set : 0,
				data[3] > other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for not-less-than-or-equal, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnle_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnle_ss(data, other);
		else
			return { data[0] > other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> for not-less-than.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnlt_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnlt_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] >= other[0] ? set : 0,
				data[1] >= other[1] ? set : 0,
				data[2] >= other[2] ? set : 0,
				data[3] >= other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> for not-less-than, and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpnlt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpnlt_ss(data, other);
		else
			return { data[0] >= other[0] ? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> to see if neither is NaN.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpord_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpord_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] == other[0] ? set : 0,
				data[1] == other[1] ? set : 0,
				data[2] == other[2] ? set : 0,
				data[3] == other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> to see if neither is NaN and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpord_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpord_ss(data, other);
		else
			return { Algorithms::Math::is_nan(data[0]) && Algorithms::Math::is_nan(other[0])
				? 0 : DSA::dword::set().f, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code> to see if either is NaN.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpunord_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpunord_ps(data, other);
		else {
			const int32_t set = DSA::dword::set().f;
			return {
				data[0] == other[0] ? set : 0,
				data[1] == other[1] ? set : 0,
				data[2] == other[2] ? set : 0,
				data[3] == other[3] ? set : 0
			};
		}
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> to see if either is NaN and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 cmpunord_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_cmpunord_ss(data, other);
		else
			return { Algorithms::Math::is_nan(data[0]) && Algorithms::Math::is_nan(other[0])
				? DSA::dword::set().f : 0, data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for equality.
	/// </summary>
	[[nodiscard]] constexpr int comieq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comieq_ss(data, other);
		else
			return data[0] == other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for greater-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr int comige_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comige_ss(data, other);
		else
			return data[0] >= other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for greater-than.
	/// </summary>
	[[nodiscard]] constexpr int comigt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comigt_ss(data, other);
		else
			return data[0] > other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for less-than-or-equal.
	/// </summary>
	[[nodiscard]] constexpr int comile_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comile_ss(data, other);
		else
			return data[0] <= other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for less-than.
	/// </summary>
	[[nodiscard]] constexpr int comilt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comilt_ss(data, other);
		else
			return data[0] < other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for not-equal
	/// </summary>
	[[nodiscard]] constexpr int comineq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_comineq_ss(data, other);
		else
			return data[0] != other[0]; //? qnan exception?
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for equality. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomieq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomieq_ss(data, other);
		else
			return data[0] == other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for greater-than-or-equal. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomige_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomige_ss(data, other);
		else
			return data[0] >= other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for greater-than. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomigt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomigt_ss(data, other);
		else
			return data[0] > other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for less-than-or-equal. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomile_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomile_ss(data, other);
		else
			return data[0] <= other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for less-than. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomilt_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomilt_ss(data, other);
		else
			return data[0] < other[0];
	}

	/// <summary>
	/// Compare the lower 32-bit integer in <code>this</code> and <code>other</code> for not-equal. i32x4 instruction will not signal an exception for QNaNs.
	/// </summary>
	[[nodiscard]] constexpr int ucomineq_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_ucomineq_ss(data, other);
		else
			return data[0] != other[0];
	}

#pragma endregion

#pragma region Logical

	/// <summary>
	/// Compute the bitwise AND of packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 and_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_and_ps(data, other);
		else
			return {
				data[0] & other[0],
				data[1] & other[1],
				data[2] & other[2],
				data[3] & other[3]
			};
	}

	/// <summary>
	/// Compute the bitwise AND-NOT of packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 andnot_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_andnot_ps(data, other);
		else
			return {
				data[0] & ~other[0],
				data[1] & ~other[1],
				data[2] & ~other[2],
				data[3] & ~other[3]
			};
	}

	/// <summary>
	/// Compute the bitwise OR of packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 or_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_or_ps(data, other);
		else
			return {
				data[0] | other[0],
				data[1] | other[1],
				data[2] | other[2],
				data[3] | other[3]
			};
	}

	/// <summary>
	/// Compute the bitwise XOR of packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 xor_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_xor_ps(data, other);
		else
			return {
				data[0] ^ other[0],
				data[1] ^ other[1],
				data[2] ^ other[2],
				data[3] ^ other[3]
			};
	}

#pragma endregion

#pragma region Miscellaneous

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 max_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_max_ps(data, other);
		else
			return {
				data[0] >= other[0] ? data[0] : other[0],
				data[1] >= other[1] ? data[1] : other[1],
				data[2] >= other[2] ? data[2] : other[2],
				data[3] >= other[3] ? data[3] : other[3]
			};
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 max_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_max_ss(data, other);
		else
			return { data[0] >= other[0] ? data[0] : other[0], data[1], data[2], data[3] };
	}

	/// <summary>
	/// Compare packed 32-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 min_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_min_ps(data, other);
		else
			return {
				data[0] <= other[0] ? data[0] : other[0],
				data[1] <= other[1] ? data[1] : other[1],
				data[2] <= other[2] ? data[2] : other[2],
				data[3] <= other[3] ? data[3] : other[3]
			};
	}

	/// <summary>
	/// Compare the lower 32-bit integers in <code>this</code> and <code>other</code> and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 min_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_min_ss(data, other);
		else
			return { data[0] <= other[0] ? data[0] : other[0], data[1], data[2], data[3] };
	}

	/// <summary>
	/// Set each bit of mask <code>this</code> based on the most significant bit of the corresponding packed 32-bit integer in <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr int movemask_ps() const noexcept {
		if constexpr (has_sse)
			return _mm_movemask_ps(data);
		else
			return ((data[0] & 0x80000000) | ((data[1] & 0x80000000) >> 1)
				| ((data[2] & 0x80000000) >> 2) | ((data[3] & 0x80000000) >> 3)) >> 28; //? is this even correct?
	}

#pragma endregion

#pragma region Move

	/// <summary>
	/// Move the lower 32-bit integer from <code>other</code> and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 move_ss(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_move_ss(data, other);
		else
			return { other[0], data[1], data[2], data[3] };
	}

	/// <summary>
	/// Move the upper 2 32-bit integers from <code>other</code> to the lower 2 elements and copy the upper 2 elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 movehl_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_movehl_ps(data, other);
		else
			return { other[2], other[3], data[2], data[3] };
	}

	/// <summary>
	/// Move the lower 2 32-bit integers from <code>other</code> to the upper 2 elements and copy the lower 2 elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 movelh_ps(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_movelh_ps(data, other);
		else
			return { data[0], data[1], other[0], other[1] };
	}

#pragma endregion

#pragma region Set

	/// <summary>
	/// Broadcast 32-bit integer to all elements of this.  This intrinsic may generate vpbroadcastd.
	/// </summary>
	constexpr void broadcast(const int32_t value) noexcept {
		if constexpr (has_sse)
			data = _mm_set1_epi32(value);
		else
			data = { value, value, value, value };
	}

	/// <summary>
	/// Set packed 32-bit integers in <code>this</code> with the supplied values.
	/// </summary>
	constexpr void set(const int32_t e0, const int32_t e1, const int32_t e2, const int32_t e3) noexcept {
		if constexpr (has_sse)
			data = _mm_setr_epi32(e0, e1, e2, e3);
		else
			data = { e0, e1, e2, e3 };
	}

	/// <summary>
	/// Set all elements to zero in <code>this</code>.
	/// </summary>
	constexpr void zero() noexcept {
		if constexpr (has_sse)
			data = _mm_setzero_si128();
		else
			data = { 0, 0, 0, 0 };
	}

#pragma endregion

#pragma region Store

	/// <summary>
	/// Store 128-bits (composed of 4 packed 32-bit integers) from <code>this</code> into destination. destination must be aligned on a 16-byte boundary or a general-protection exception may be generated.
	/// </summary>
	constexpr void store_ps(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_store_ps(destination, data);
		else
			std::copy(data.begin(), data.end(), destination);
	}

	/// <summary>
	/// Store the lower 32-bit integer from <code>this</code> into 4 contiguous elements in memory. destination must be aligned on a 16-byte boundary or a general-protection exception may be generated.
	/// </summary>
	constexpr void store_ps1(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_store_ps1(destination, data);
		else {
			destination[0] = data[0];
			destination[1] = data[1];
			destination[2] = data[2];
			destination[3] = data[3];
		}
	}

	/// <summary>
	/// Store the lower 32-bit integer from <code>this</code> into destination. destination does not need to be aligned on any particular boundary.
	/// </summary>
	constexpr void store_ss(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_store_ss(destination, data);
		else
			*destination = data[0];
	}

	/// <summary>
	/// Store 4 32-bit integers from <code>this</code> into destination in reverse order. destination must be aligned on a 16-byte boundary or a general-protection exception may be generated.
	/// </summary>
	constexpr void storer_ps(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_storer_ps(destination, data);
		else {
			destination[0] = data[3];
			destination[1] = data[2];
			destination[2] = data[1];
			destination[3] = data[0];
		}
	}

	/// <summary>
	/// Store 128-bits (composed of 4 packed 32-bit integers) from <code>this</code> into destination. destination does not need to be aligned on any particular boundary.
	/// </summary>
	constexpr void storeu_ps(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_storeu_ps(destination, data);
		else
			std::copy(data.begin(), data.end(), destination);
	}

	/// <summary>
	/// Store 128-bits (composed of 4 packed 32-bit integers) from <code>this</code> into destination using a non-temporal memory hint. destination must be aligned on a 16-byte boundary or a general-protection exception may be generated.
	/// </summary>
	constexpr void stream_ps(int32_t* destination) const noexcept {
		if constexpr (has_sse)
			_mm_stream_ps(destination, data);
		else
			return; //! incomplete
	}

#pragma endregion

#pragma endregion

#pragma region Other

	[[nodiscard]] constexpr uintmax_t hash() const noexcept {
		return Algorithms::hash(data);
	}

	constexpr void swap(i32x4& other) noexcept {
		T temporary = other.data;
		other.data = data;
		data = temporary;
	}

#pragma endregion

#pragma region Operators

	[[nodiscard]] explicit constexpr operator __m128() const noexcept {
		return _mm_castsi128_ps(data);
	}

	[[nodiscard]] explicit constexpr operator __m128d() const noexcept {
		return _mm_castsi128_pd(data);
	}

	[[nodiscard]] explicit constexpr operator T() const noexcept {
		return data;
	}

	[[nodiscard]] constexpr i32x4 operator+(const i32x4 other) const noexcept {
		return add_ps(other);
	}

	[[nodiscard]] constexpr i32x4 operator/(const i32x4 other) const noexcept {
		return div_ps(other);
	}

	[[nodiscard]] constexpr i32x4 operator*(const i32x4 other) const noexcept {
		return mul_ps(other);
	}

	[[nodiscard]] constexpr i32x4 operator-(const i32x4 other) const noexcept {
		return sub_ps(other);
	}

	[[nodiscard]] constexpr operator int32_t*() noexcept {
		return reinterpret_cast_single_pointer<int32_t>(data);
	}

	[[nodiscard]] constexpr operator const int32_t*() const noexcept {
		return reinterpret_cast_single_pointer<const int32_t>(data);
	}

	friend std::ostream& operator<<(std::ostream& ostream, const i32x4 t) {
		ostream << '{' << t[0] << ", " << t[1] << ", " << t[2] << ", " << t[3] << '}';
		return ostream;
	}

#pragma endregion

};
#endif

*/