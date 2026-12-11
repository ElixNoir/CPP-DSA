#pragma once

#pragma region Flags

#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_AMD64) || defined(_M_X64)
    #include <immintrin.h>
    #define HAS_X86_SIMD 1
#endif

// --- SSE1 ---
#if defined(__SSE__) || defined(_M_AMD64) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
    inline constexpr bool has_sse = true;
#else
    inline constexpr bool has_sse = false;
#endif

// --- SSE2 ---
#if defined(__SSE2__) || defined(_M_AMD64) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
    inline constexpr bool has_sse2 = true;
#else
    inline constexpr bool has_sse2 = false;
#endif

// --- SSE3, SSSE3, SSE4.1, SSE4.2 ---
// Note: MSVC lacks granular macros between SSE2 and AVX, so __AVX__ implies SSE3..SSE4.2 on MSVC.
#if defined(__SSE3__) || (defined(_MSC_VER) && defined(__AVX__))
    inline constexpr bool has_sse3 = true;
#else
    inline constexpr bool has_sse3 = false;
#endif

#if defined(__SSSE3__) || (defined(_MSC_VER) && defined(__AVX__))
    inline constexpr bool has_ssse3 = true;
#else
    inline constexpr bool has_ssse3 = false;
#endif

#if defined(__SSE4_1__) || (defined(_MSC_VER) && defined(__AVX__))
    inline constexpr bool has_sse4_1 = true;
#else
    inline constexpr bool has_sse4_1 = false;
#endif

#if defined(__SSE4_2__) || (defined(_MSC_VER) && defined(__AVX__))
    inline constexpr bool has_sse4_2 = true;
#else
    inline constexpr bool has_sse4_2 = false;
#endif

// --- AVX & AVX2 ---
#if defined(__AVX__)
    inline constexpr bool has_avx = true;
#else
    inline constexpr bool has_avx = false;
#endif

#if defined(__AVX2__)
    inline constexpr bool has_avx2 = true;
#else
    inline constexpr bool has_avx2 = false;
#endif

// --- FMA (Fused Multiply-Add, usually paired with AVX2) ---
#if defined(__FMA__) || (defined(_MSC_VER) && defined(__AVX2__))
    inline constexpr bool has_fma = true;
#else
    inline constexpr bool has_fma = false;
#endif

// --- AVX-512 (Foundation + Common Desktop/Server Subsets) ---
#if defined(__AVX512F__)
    inline constexpr bool has_avx512f = true;
#else
    inline constexpr bool has_avx512f = false;
#endif

#if defined(__AVX512CD__)
    inline constexpr bool has_avx512cd = true;
#else
    inline constexpr bool has_avx512cd = false;
#endif

#if defined(__AVX512VL__)
    inline constexpr bool has_avx512vl = true;
#else
    inline constexpr bool has_avx512vl = false;
#endif

#if defined(__AVX512BW__)
    inline constexpr bool has_avx512bw = true;
#else
    inline constexpr bool has_avx512bw = false;
#endif

#if defined(__AVX512DQ__)
    inline constexpr bool has_avx512dq = true;
#else
    inline constexpr bool has_avx512dq = false;
#endif

#pragma endregion

template <typename Fallback, bool UseSSE2 = has_sse2>
struct SIMD128Storage {
	using type = Fallback;
};

template <typename Fallback>
struct SIMD128Storage<Fallback, true> {
	using type = __m128i;
};