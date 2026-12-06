#include "literal_matcher.h"

#include <bit>

#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#endif

using std::countr_zero;
using std::size_t;
using std::span;
using std::string_view;
using std::uint8_t;
using std::uint32_t;

namespace logq
{
#if defined(__x86_64__) || defined(__i386__)
// Keep AVX2 instructions inside this function so CPU detection stays portable
__attribute__((target("avx2")))
bool literal_matcher::scan_avx2(string_view text, span<uint8_t> found) const
{
    size_t position = 0;
    while (text.size() - position >= 32)
    {
        const __m256i bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(text.data() + position));
        __m256i possible = _mm256_setzero_si256();
        for (unsigned char first : first_bytes)
        {
            const __m256i equal = _mm256_cmpeq_epi8(bytes, _mm256_set1_epi8(static_cast<char>(first)));
            possible = _mm256_or_si256(possible, equal);
        }
        uint32_t mask = static_cast<uint32_t>(_mm256_movemask_epi8(possible));
        // The lowest set bit is the next candidate in the original byte order
        while (mask != 0)
        {
            if (check_candidate(text, position + countr_zero(mask), found))
            {
                return true;
            }
            mask &= mask - 1;
        }
        position += 32;
    }
    // Never load a full vector past the end of the string
    if (found.empty() && mode == match_mode::substring)
    {
        return contains_substring(text.substr(position));
    }
    return scan_scalar(text, position, found);
}
#else
bool literal_matcher::scan_avx2(string_view text, span<uint8_t> found) const
{
    return scan_scalar(text, 0, found);
}
#endif
}
