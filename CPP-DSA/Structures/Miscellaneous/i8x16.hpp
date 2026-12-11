#pragma once

#include "SIMD.hpp"

/*

struct i8x16 {
	using Lanes = std::array<int8_t, 16>;
	using Words = std::array<uint16_t, 8>;
	using T = SIMD128Storage<Lanes>::type;
	T data{};

	[[nodiscard]] static constexpr T make_lanes(const Lanes& lanes) noexcept {
		return std::bit_cast<T>(lanes);
	}
	[[nodiscard]] constexpr __m128i native() const noexcept { return std::bit_cast<__m128i>(data); }
	[[nodiscard]] static constexpr i8x16 from_native(const __m128i value) noexcept {
		i8x16 result;
		result.data = std::bit_cast<T>(value);
		return result;
	}

	[[nodiscard]] constexpr Lanes to_array() const noexcept {
		return std::bit_cast<Lanes>(data);
	}

	[[nodiscard]] static constexpr int8_t from_bits(const uint8_t value) noexcept {
		return std::bit_cast<int8_t>(value);
	}
	[[nodiscard]] constexpr Words words() const noexcept { return std::bit_cast<Words>(data); }
	[[nodiscard]] static constexpr i8x16 from_words(const Words& words) noexcept {
		i8x16 result;
		result.data = std::bit_cast<T>(words);
		return result;
	}
	[[nodiscard]] static constexpr i8x16 from_dwords(const std::array<int32_t, 4>& dwords) noexcept {
		i8x16 result;
		result.data = std::bit_cast<T>(dwords);
		return result;
	}

public:
	i8x16() noexcept = default;
	[[nodiscard]] constexpr explicit i8x16(const int8_t value) noexcept : data(make_lanes(Lanes{
		value, value, value, value, value, value, value, value,
		value, value, value, value, value, value, value, value })) {}
	[[nodiscard]] constexpr explicit i8x16(const Lanes& lanes) noexcept : data(make_lanes(lanes)) {}
	template <typename U = T>
	requires (sizeof(U) == 16 && !std::is_same_v<U, Lanes>)
	[[nodiscard]] constexpr explicit i8x16(const U value) noexcept : data(value) {}
	[[nodiscard]] constexpr i8x16(const int8_t e0, const int8_t e1, const int8_t e2, const int8_t e3,
		const int8_t e4, const int8_t e5, const int8_t e6, const int8_t e7,
		const int8_t e8, const int8_t e9, const int8_t e10, const int8_t e11,
		const int8_t e12, const int8_t e13, const int8_t e14, const int8_t e15) noexcept
		: data(make_lanes({ e0, e1, e2, e3, e4, e5, e6, e7, e8, e9, e10, e11, e12, e13, e14, e15 })) {}

	[[nodiscard]] constexpr int8_t operator[](const std::size_t index) const noexcept { return to_array()[index]; }

	[[nodiscard]] constexpr i8x16 add_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_add_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = from_bits(static_cast<uint8_t>((*this)[i]) + static_cast<uint8_t>(other[i]));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 sub_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sub_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = from_bits(static_cast<uint8_t>(static_cast<uint8_t>((*this)[i]) - static_cast<uint8_t>(other[i])));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 adds_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_adds_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = static_cast<int8_t>(std::clamp(static_cast<int>((*this)[i]) + other[i], -128, 127));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 adds_epu8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_adds_epu8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = from_bits(static_cast<uint8_t>(std::min(static_cast<unsigned>(static_cast<uint8_t>((*this)[i]))
					+ static_cast<unsigned>(static_cast<uint8_t>(other[i])), 255u)));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 subs_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_subs_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = static_cast<int8_t>(std::clamp(static_cast<int>((*this)[i]) - other[i], -128, 127));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 subs_epu8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_subs_epu8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const unsigned lhs = static_cast<uint8_t>((*this)[i]);
				const unsigned rhs = static_cast<uint8_t>(other[i]);
				result[i] = from_bits(static_cast<uint8_t>(lhs > rhs ? lhs - rhs : 0));
			}
			return i8x16(result);
		}
	}

	[[nodiscard]] constexpr i8x16 cmpeq_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_cmpeq_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits((*this)[i] == other[i] ? 0xFF : 0);
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 cmpgt_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_cmpgt_epi8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits((*this)[i] > other[i] ? 0xFF : 0);
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 cmplt_epi8(const i8x16 other) const noexcept { return other.cmpgt_epi8(*this); }
	[[nodiscard]] constexpr i8x16 cmpge_epi8(const i8x16 other) const noexcept { return cmplt_epi8(other).andnot_si128(i8x16(-1)); }
	[[nodiscard]] constexpr i8x16 cmple_epi8(const i8x16 other) const noexcept { return cmpgt_epi8(other).andnot_si128(i8x16(-1)); }
	[[nodiscard]] constexpr i8x16 cmpneq_epi8(const i8x16 other) const noexcept { return cmpeq_epi8(other).andnot_si128(i8x16(-1)); }

	[[nodiscard]] constexpr i8x16 cmpgt_epu8(const i8x16 other) const noexcept {
		const i8x16 sign(0x80);
		return xor_si128(sign).cmpgt_epi8(other.xor_si128(sign));
	}
	[[nodiscard]] constexpr i8x16 cmplt_epu8(const i8x16 other) const noexcept { return other.cmpgt_epu8(*this); }
	[[nodiscard]] constexpr i8x16 min_epu8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_min_epu8(native(), other.native()));
		else { const i8x16 greater = cmpgt_epu8(other); return greater.and_si128(other).or_si128(greater.andnot_si128(*this)); }
	}
	[[nodiscard]] constexpr i8x16 max_epu8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_max_epu8(native(), other.native()));
		else { const i8x16 greater = cmpgt_epu8(other); return greater.and_si128(*this).or_si128(greater.andnot_si128(other)); }
	}
	[[nodiscard]] constexpr i8x16 min_epi8(const i8x16 other) const noexcept {
		return cmpgt_epi8(other).and_si128(other).or_si128(cmpgt_epi8(other).andnot_si128(*this));
	}
	[[nodiscard]] constexpr i8x16 max_epi8(const i8x16 other) const noexcept {
		return cmpgt_epi8(other).and_si128(*this).or_si128(cmpgt_epi8(other).andnot_si128(other));
	}
	[[nodiscard]] constexpr i8x16 avg_epu8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_avg_epu8(native(), other.native()));
		else {
			Lanes result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = from_bits(static_cast<uint8_t>((static_cast<unsigned>(static_cast<uint8_t>((*this)[i]))
					+ static_cast<unsigned>(static_cast<uint8_t>(other[i])) + 1) / 2));
			return i8x16(result);
		}
	}

	[[nodiscard]] constexpr i8x16 add_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_add_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>(lhs[i] + rhs[i]);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 sub_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sub_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>(lhs[i] - rhs[i]);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 adds_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_adds_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const int sum = static_cast<int>(std::bit_cast<int16_t>(lhs[i])) + std::bit_cast<int16_t>(rhs[i]);
				result[i] = std::bit_cast<uint16_t>(static_cast<int16_t>(std::clamp(sum, -32768, 32767)));
			}
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 adds_epu16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_adds_epu16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i)
				result[i] = static_cast<uint16_t>(std::min(static_cast<uint32_t>(lhs[i]) + rhs[i], 65535u));
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 subs_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_subs_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const int difference = static_cast<int>(std::bit_cast<int16_t>(lhs[i])) - std::bit_cast<int16_t>(rhs[i]);
				result[i] = std::bit_cast<uint16_t>(static_cast<int16_t>(std::clamp(difference, -32768, 32767)));
			}
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 subs_epu16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_subs_epu16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = lhs[i] > rhs[i] ? lhs[i] - rhs[i] : 0;
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 avg_epu16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_avg_epu16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>((static_cast<uint32_t>(lhs[i]) + rhs[i] + 1) / 2);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 min_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_min_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = std::bit_cast<uint16_t>(std::min(std::bit_cast<int16_t>(lhs[i]), std::bit_cast<int16_t>(rhs[i])));
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 max_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_max_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = std::bit_cast<uint16_t>(std::max(std::bit_cast<int16_t>(lhs[i]), std::bit_cast<int16_t>(rhs[i])));
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 mullo_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_mullo_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>(static_cast<uint32_t>(lhs[i]) * rhs[i]);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 mulhi_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_mulhi_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const int32_t product = static_cast<int32_t>(std::bit_cast<int16_t>(lhs[i])) * std::bit_cast<int16_t>(rhs[i]);
				result[i] = static_cast<uint16_t>(static_cast<uint32_t>(product) >> 16);
			}
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 mulhi_epu16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_mulhi_epu16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>((static_cast<uint32_t>(lhs[i]) * rhs[i]) >> 16);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 cmpeq_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_cmpeq_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = lhs[i] == rhs[i] ? 0xFFFF : 0;
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 cmpgt_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_cmpgt_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) result[i] = std::bit_cast<int16_t>(lhs[i]) > std::bit_cast<int16_t>(rhs[i]) ? 0xFFFF : 0;
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 cmpgt_epu16(const i8x16 other) const noexcept {
		const Words lhs = words(), rhs = other.words();
		Words result{};
		for (std::size_t i = 0; i < result.size(); ++i) result[i] = lhs[i] > rhs[i] ? 0xFFFF : 0;
		return from_words(result);
	}
	[[nodiscard]] constexpr i8x16 min_epu16(const i8x16 other) const noexcept {
		const Words lhs = words(), rhs = other.words();
		Words result{};
		for (std::size_t i = 0; i < result.size(); ++i) result[i] = std::min(lhs[i], rhs[i]);
		return from_words(result);
	}
	[[nodiscard]] constexpr i8x16 max_epu16(const i8x16 other) const noexcept {
		const Words lhs = words(), rhs = other.words();
		Words result{};
		for (std::size_t i = 0; i < result.size(); ++i) result[i] = std::max(lhs[i], rhs[i]);
		return from_words(result);
	}
	[[nodiscard]] constexpr i8x16 madd_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_madd_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			std::array<uint32_t, 4> result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const int32_t first = static_cast<int32_t>(std::bit_cast<int16_t>(lhs[i * 2])) * std::bit_cast<int16_t>(rhs[i * 2]);
				const int32_t second = static_cast<int32_t>(std::bit_cast<int16_t>(lhs[i * 2 + 1])) * std::bit_cast<int16_t>(rhs[i * 2 + 1]);
				result[i] = static_cast<uint32_t>(first) + static_cast<uint32_t>(second);
			}
			return from_dwords(std::bit_cast<std::array<int32_t, 4>>(result));
		}
	}
	[[nodiscard]] constexpr i8x16 slli_epi16(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sll_epi16(native(), _mm_cvtsi32_si128(count >= 16 ? 16 : static_cast<int>(count))));
		else {
			const Words source = words();
			Words result{};
			if (count < 16) for (std::size_t i = 0; i < result.size(); ++i) result[i] = static_cast<uint16_t>(source[i] << count);
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 srli_epi16(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_srl_epi16(native(), _mm_cvtsi32_si128(count >= 16 ? 16 : static_cast<int>(count))));
		else {
			const Words source = words();
			Words result{};
			if (count < 16) for (std::size_t i = 0; i < result.size(); ++i) result[i] = source[i] >> count;
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 srai_epi16(const unsigned count) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_sra_epi16(native(), _mm_cvtsi32_si128(count >= 16 ? 16 : static_cast<int>(count))));
		else {
			const Words source = words();
			Words result{};
			for (std::size_t i = 0; i < result.size(); ++i) {
				const int16_t value = std::bit_cast<int16_t>(source[i]);
				if (count >= 16) result[i] = value < 0 ? 0xFFFF : 0;
				else if (count == 0) result[i] = source[i];
				else {
					uint16_t shifted = source[i] >> count;
					if (value < 0) shifted |= static_cast<uint16_t>(0xFFFFu << (16 - count));
					result[i] = shifted;
				}
			}
			return from_words(result);
		}
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i8x16 slli_epi16() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_slli_epi16(native(), COUNT));
		else return slli_epi16(COUNT);
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i8x16 srli_epi16() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_srli_epi16(native(), COUNT));
		else return srli_epi16(COUNT);
	}
	template <unsigned COUNT>
	[[nodiscard]] constexpr i8x16 srai_epi16() const noexcept {
		static_assert(COUNT < 256);
		if constexpr (has_sse2) return from_native(_mm_srai_epi16(native(), COUNT));
		else return srai_epi16(COUNT);
	}
	[[nodiscard]] constexpr i8x16 packs_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_packs_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Lanes result{};
			for (std::size_t i = 0; i < 8; ++i) result[i] = static_cast<int8_t>(std::clamp(static_cast<int>(std::bit_cast<int16_t>(lhs[i])), -128, 127));
			for (std::size_t i = 0; i < 8; ++i) result[i + 8] = static_cast<int8_t>(std::clamp(static_cast<int>(std::bit_cast<int16_t>(rhs[i])), -128, 127));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 packus_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_packus_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			Lanes result{};
			for (std::size_t i = 0; i < 8; ++i) result[i] = from_bits(static_cast<uint8_t>(std::clamp(static_cast<int>(std::bit_cast<int16_t>(lhs[i])), 0, 255)));
			for (std::size_t i = 0; i < 8; ++i) result[i + 8] = from_bits(static_cast<uint8_t>(std::clamp(static_cast<int>(std::bit_cast<int16_t>(rhs[i])), 0, 255)));
			return i8x16(result);
		}
	}
	[[nodiscard]] constexpr i8x16 packs_epi32(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_packs_epi32(native(), other.native()));
		else {
			const std::array<int32_t, 4> lhs = std::bit_cast<std::array<int32_t, 4>>(data);
			const std::array<int32_t, 4> rhs = std::bit_cast<std::array<int32_t, 4>>(other.data);
			Words result{};
			for (std::size_t i = 0; i < 4; ++i) result[i] = std::bit_cast<uint16_t>(static_cast<int16_t>(std::clamp(lhs[i], -32768, 32767)));
			for (std::size_t i = 0; i < 4; ++i) result[i + 4] = std::bit_cast<uint16_t>(static_cast<int16_t>(std::clamp(rhs[i], -32768, 32767)));
			return from_words(result);
		}
	}
	[[nodiscard]] constexpr i8x16 unpacklo_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpacklo_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			return from_words({ lhs[0], rhs[0], lhs[1], rhs[1], lhs[2], rhs[2], lhs[3], rhs[3] });
		}
	}
	[[nodiscard]] constexpr i8x16 unpackhi_epi16(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpackhi_epi16(native(), other.native()));
		else {
			const Words lhs = words(), rhs = other.words();
			return from_words({ lhs[4], rhs[4], lhs[5], rhs[5], lhs[6], rhs[6], lhs[7], rhs[7] });
		}
	}

	[[nodiscard]] constexpr i8x16 and_si128(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_and_si128(native(), other.native()));
		else { Lanes result{}; for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits(static_cast<uint8_t>((*this)[i]) & static_cast<uint8_t>(other[i])); return i8x16(result); }
	}
	[[nodiscard]] constexpr i8x16 andnot_si128(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_andnot_si128(native(), other.native()));
		else { Lanes result{}; for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits(static_cast<uint8_t>(~static_cast<uint8_t>((*this)[i])) & static_cast<uint8_t>(other[i])); return i8x16(result); }
	}
	[[nodiscard]] constexpr i8x16 or_si128(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_or_si128(native(), other.native()));
		else { Lanes result{}; for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits(static_cast<uint8_t>((*this)[i]) | static_cast<uint8_t>(other[i])); return i8x16(result); }
	}
	[[nodiscard]] constexpr i8x16 xor_si128(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_xor_si128(native(), other.native()));
		else { Lanes result{}; for (std::size_t i = 0; i < result.size(); ++i) result[i] = from_bits(static_cast<uint8_t>((*this)[i]) ^ static_cast<uint8_t>(other[i])); return i8x16(result); }
	}

	[[nodiscard]] constexpr i8x16 unpacklo_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpacklo_epi8(native(), other.native()));
		else { Lanes out{}; for (std::size_t i = 0; i < 8; ++i) { out[i * 2] = (*this)[i]; out[i * 2 + 1] = other[i]; } return i8x16(out); }
	}
	[[nodiscard]] constexpr i8x16 unpackhi_epi8(const i8x16 other) const noexcept {
		if constexpr (has_sse2) return from_native(_mm_unpackhi_epi8(native(), other.native()));
		else { Lanes out{}; for (std::size_t i = 0; i < 8; ++i) { out[i * 2] = (*this)[i + 8]; out[i * 2 + 1] = other[i + 8]; } return i8x16(out); }
	}

	template <int CONTROL>
	[[nodiscard]] constexpr i8x16 shufflelo_epi16() const noexcept {
		static_assert(CONTROL >= 0 && CONTROL <= 255);
		if constexpr (has_sse2) return from_native(_mm_shufflelo_epi16(native(), CONTROL));
		else { Lanes out = to_array(); for (std::size_t i = 0; i < 4; ++i) { const std::size_t from = (CONTROL >> (i * 2)) & 3; out[i * 2] = (*this)[from * 2]; out[i * 2 + 1] = (*this)[from * 2 + 1]; } return i8x16(out); }
	}
	template <int CONTROL>
	[[nodiscard]] constexpr i8x16 shufflehi_epi16() const noexcept {
		static_assert(CONTROL >= 0 && CONTROL <= 255);
		if constexpr (has_sse2) return from_native(_mm_shufflehi_epi16(native(), CONTROL));
		else { Lanes out = to_array(); for (std::size_t i = 0; i < 4; ++i) { const std::size_t from = (CONTROL >> (i * 2)) & 3; out[i * 2 + 8] = (*this)[from * 2 + 8]; out[i * 2 + 9] = (*this)[from * 2 + 9]; } return i8x16(out); }
	}
	template <int COUNT>
	[[nodiscard]] constexpr i8x16 slli_si128() const noexcept {
		static_assert(COUNT >= 0 && COUNT <= 255);
		if constexpr (has_sse2) return from_native(_mm_slli_si128(native(), COUNT));
		else { Lanes out{}; if constexpr (COUNT < 16) for (std::size_t i = COUNT; i < 16; ++i) out[i] = (*this)[i - COUNT]; return i8x16(out); }
	}
	template <int COUNT>
	[[nodiscard]] constexpr i8x16 srli_si128() const noexcept {
		static_assert(COUNT >= 0 && COUNT <= 255);
		if constexpr (has_sse2) return from_native(_mm_srli_si128(native(), COUNT));
		else { Lanes out{}; if constexpr (COUNT < 16) for (std::size_t i = 0; i + COUNT < 16; ++i) out[i] = (*this)[i + COUNT]; return i8x16(out); }
	}

	[[nodiscard]] constexpr int movemask_epi8() const noexcept {
		if constexpr (has_sse2) return _mm_movemask_epi8(native());
		else { int mask = 0; for (std::size_t i = 0; i < 16; ++i) if ((*this)[i] < 0) mask |= 1 << i; return mask; }
	}
	[[nodiscard]] constexpr int movemask_epi32() const noexcept {
		const int mask = movemask_epi8();
		return ((mask >> 3) & 1) | ((mask >> 6) & 2) | ((mask >> 9) & 4) | ((mask >> 12) & 8);
	}

	[[nodiscard]] static constexpr i8x16 load(const int8_t* source) noexcept {
		if constexpr (has_sse2) return from_native(_mm_load_si128(reinterpret_cast<const __m128i*>(source)));
		else { Lanes result{}; for (std::size_t i = 0; i < 16; ++i) result[i] = source[i]; return i8x16(result); }
	}
	[[nodiscard]] static constexpr i8x16 loadu(const int8_t* source) noexcept {
		if constexpr (has_sse2) return from_native(_mm_loadu_si128(reinterpret_cast<const __m128i*>(source)));
		else { Lanes result{}; for (std::size_t i = 0; i < 16; ++i) result[i] = source[i]; return i8x16(result); }
	}
	constexpr void store(int8_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_store_si128(reinterpret_cast<__m128i*>(destination), native());
		else for (std::size_t i = 0; i < 16; ++i) destination[i] = (*this)[i];
	}
	constexpr void storeu(int8_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_storeu_si128(reinterpret_cast<__m128i*>(destination), native());
		else for (std::size_t i = 0; i < 16; ++i) destination[i] = (*this)[i];
	}
	constexpr void stream_si128(int8_t* destination) const noexcept {
		if constexpr (has_sse2) _mm_stream_si128(reinterpret_cast<__m128i*>(destination), native());
		else store(destination);
	}
	[[nodiscard]] constexpr uintmax_t hash() const noexcept {
		uintmax_t result = 14695981039346656037ull;
		for (const int8_t lane : to_array())
			result = (result ^ static_cast<uint8_t>(lane)) * 1099511628211ull;
		return result;
	}
	constexpr void swap(i8x16& other) noexcept { const T temporary = data; data = other.data; other.data = temporary; }
	[[nodiscard]] explicit constexpr operator T() const noexcept { return data; }
	[[nodiscard]] constexpr i8x16 operator+(const i8x16 other) const noexcept { return add_epi8(other); }
	[[nodiscard]] constexpr i8x16 operator-(const i8x16 other) const noexcept { return sub_epi8(other); }

	friend std::ostream& operator<<(std::ostream& stream, const i8x16 value) {
		stream << '{';
		for (std::size_t i = 0; i < 16; ++i) stream << (i ? ", " : "") << static_cast<int>(value[i]);
		return stream << '}';
	}
};

#if 0

	[[nodiscard]] constexpr i32x4(const int8_t value) noexcept : data(_mm_set1_epi8(value)) {}
	[[nodiscard]] constexpr i32x4(const int16_t value) noexcept : data(_mm_set1_epi16(value)) {}
	[[nodiscard]] constexpr i32x4(const int64_t value) noexcept : data(_mm_set1_epi64(value)) {}

	[[nodiscard]] constexpr i32x4(const int8_t e0, const int8_t e1, const int8_t e2, const int8_t e3,
		const int8_t e4, const int8_t e5, const int8_t e6, const int8_t e7,
		const int8_t e8, const int8_t e9, const int8_t e10, const int8_t e11,
		const int8_t e12, const int8_t e13, const int8_t e14, const int8_t e15)
		noexcept : data(_mm_setr_epi8(e0, e1, e2, e3, e4, e5, e6, e7, e8, e9, e10, e11, e12, e13, e14, e15)) {}
	[[nodiscard]] constexpr i32x4(const int16_t e0, const int16_t e1, const int16_t e2, const int16_t e3,
		const int16_t e4, const int16_t e5, const int16_t e6, const int16_t e7)
		noexcept : data(_mm_setr_epi16(e0, e1, e2, e3, e4, e5, e6, e7)) {}
	[[nodiscard]] constexpr i32x4(const int64_t e0, const int64_t e1)
		noexcept : data(_mm_setr_epi64(e0, e1)) {}

#pragma region Addition

	/// <summary>
	/// Add packed 8-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	template <bool IGNORE_CARRY = false>
	[[nodiscard]] constexpr i32x4 add_epi8(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_add_epi8(data, other);
		else {
			const auto x = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto y = std::bit_cast<std::array<uint64_t, 2>>(other);
			if constexpr (IGNORE_CARRY) {
				x[0] += y[0];
				x[1] += y[1];
			}
			else {
				x[0] = Algorithms::Bitwise::add_epi8(x[0], y[0]);
				x[1] = Algorithms::Bitwise::add_epi8(x[1], y[1]);
			}
			return std::bit_cast<T>(x);
		}
	}

	/// <summary>
	/// Add packed 16-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	template <bool IGNORE_CARRY = false>
	[[nodiscard]] constexpr i32x4 add_epi16(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_add_epi16(data, other);
		else {
			const auto x = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto y = std::bit_cast<std::array<uint64_t, 2>>(other);
			if constexpr (IGNORE_CARRY) {
				x[0] += y[0];
				x[1] += y[1];
			}
			else {
				x[0] = Algorithms::Bitwise::add_epi16(x[0], y[0]);
				x[1] = Algorithms::Bitwise::add_epi16(x[1], y[1]);
			}
			return std::bit_cast<T>(x);
		}
	}

	/// <summary>
	/// Add packed 64-bit integers in <code>this</code> and <code>other</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 add_epi64(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_add_epi64(data, other);
		else {
			const auto x = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto y = std::bit_cast<std::array<uint64_t, 2>>(other);
			x[0] += y[0];
			x[1] += y[1];
			return std::bit_cast<T>(x);
		}
	}

	/// <summary>
	/// Add the lower single-precision (32-bit) floating-point element in <code>this</code> and <code>other</code> and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 adds_epi8(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_adds_epi8(data, other);
		else {
			const auto x = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto y = std::bit_cast<std::array<uint64_t, 2>>(other);
			x[0] = Algorithms::Bitwise::adds_epi8(x[0], y[0]);
			x[1] = Algorithms::Bitwise::adds_epi8(x[1], y[1]);
			return std::bit_cast<T>(x);
		}
	}

	/// <summary>
	/// Add the lower single-precision (32-bit) floating-point element in <code>this</code> and <code>other</code> and copy the upper 3 packed elements from <code>this</code>.
	/// </summary>
	[[nodiscard]] constexpr i32x4 adds_epi16(i32x4 other) const noexcept {
		if constexpr (has_sse)
			return _mm_adds_epi16(data, other);
		else {
			const auto x = std::bit_cast<std::array<uint64_t, 2>>(data);
			const auto y = std::bit_cast<std::array<uint64_t, 2>>(other);
			x[0] = Algorithms::Bitwise::adds_epi16(x[0], y[0]);
			x[1] = Algorithms::Bitwise::adds_epi16(x[1], y[1]);
			return std::bit_cast<T>(x);
		}
	}

#pragma endregion

#endif

*/