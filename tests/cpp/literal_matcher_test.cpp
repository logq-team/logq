#include "literal_matcher.h"

#include <gtest/gtest.h>

#include <array>
#include <algorithm>
#include <stdexcept>
#include <sys/mman.h>
#include <unistd.h>

using logq::literal_matcher;
using logq::match_mode;
using logq::matcher_backend;
using std::any_of;
using std::array;
using std::copy;
using std::fill;
using std::invalid_argument;
using std::string;
using std::string_view;
using std::uint8_t;
using std::vector;

TEST(LiteralMatcher, FindsArbitrarySubstringsAndResetsFlags)
{
    const literal_matcher matcher({"timeout", "connection refused", "time"});
    array<uint8_t, 3> found{};
    matcher.find_matches("prefix_timeout_suffix connection refused", found);
    EXPECT_EQ(found, (array<uint8_t, 3>{1, 1, 1}));
    matcher.find_matches("TIMEOUT connection accepted", found);
    EXPECT_EQ(found, (array<uint8_t, 3>{0, 0, 0}));
}

TEST(LiteralMatcher, ChecksBothAsciiTokenBoundaries)
{
    const literal_matcher matcher({"ERROR", "WARN", "WARNING"}, match_mode::whole_token);
    array<uint8_t, 3> found{};
    matcher.find_matches("_ERROR ERROR_ ERROR2 2ERROR WARN_CODE XWARNING", found);
    EXPECT_EQ(found, (array<uint8_t, 3>{0, 0, 0}));
    matcher.find_matches("[ERROR]: (WARNING) WARN.", found);
    EXPECT_EQ(found, (array<uint8_t, 3>{1, 1, 1}));
    matcher.find_matches("WARNING", found);
    EXPECT_EQ(found, (array<uint8_t, 3>{0, 0, 1}));
}

TEST(LiteralMatcher, HandlesEmptyBinaryUtf8AndRepeatedPatterns)
{
    const literal_matcher matcher({"", string("\0W", 2), "ошибка", "aba", "aba"});
    array<uint8_t, 5> found{};
    matcher.find_matches(string("x\0W", 3) + " ошибка ababa", found);
    EXPECT_EQ(found, (array<uint8_t, 5>{1, 1, 1, 1, 1}));
    matcher.find_matches("", found);
    EXPECT_EQ(found, (array<uint8_t, 5>{1, 0, 0, 0, 0}));
    EXPECT_TRUE(matcher.contains(""));
}

TEST(LiteralMatcher, RejectsWrongFlagCountAndAllowsNoPatterns)
{
    const literal_matcher matcher({"timeout", "failed"});
    array<uint8_t, 1> found{7};
    EXPECT_THROW(matcher.find_matches("timeout", found), invalid_argument);
    EXPECT_EQ(found[0], 7);
    const literal_matcher empty({});
    EXPECT_NO_THROW(empty.find_matches("anything", {}));
    EXPECT_FALSE(empty.contains("anything"));
}

TEST(LiteralMatcherAvx2, ChecksCpuSupportBeforeSelectingTheBackend)
{
    if (literal_matcher::avx2_available())
    {
        EXPECT_NO_THROW(literal_matcher({"timeout"}, match_mode::substring, matcher_backend::avx2));
    }
    else
    {
        EXPECT_THROW(literal_matcher({"timeout"}, match_mode::substring, matcher_backend::avx2), invalid_argument);
    }
}

TEST(LiteralMatcherAvx2, MatchesScalarAtUnalignedBlockEdgesAndTruncatedWords)
{
    if (!literal_matcher::avx2_available())
    {
        GTEST_SKIP() << "AVX2 is not available";
    }
    const vector<string> patterns{"ERROR", "WARN", "WARNING", "timeout", "connection refused", "aba"};
    const string text = string(31, ' ') + "ERROR_ WARNING [timeout] connection refused ababa ERROR\r"
        + string(65, ' ');
    for (match_mode mode : {match_mode::substring, match_mode::whole_token})
    {
        const literal_matcher scalar(patterns, mode);
        const literal_matcher simd(patterns, mode, matcher_backend::avx2);
        vector<uint8_t> expected(patterns.size());
        vector<uint8_t> found(patterns.size());
        for (size_t alignment = 0; alignment < 32; ++alignment)
        {
            for (size_t length = 0; length <= 96; ++length)
            {
                SCOPED_TRACE(alignment);
                SCOPED_TRACE(length);
                const string_view view(text.data() + alignment, length);
                scalar.find_matches(view, expected);
                simd.find_matches(view, found);
                EXPECT_EQ(found, expected);
                const bool matches = any_of(expected.begin(), expected.end(), [](uint8_t flag)
                {
                    return flag != 0;
                });
                EXPECT_EQ(scalar.contains(view), matches);
                EXPECT_EQ(simd.contains(view), matches);
            }
        }
    }
}

TEST(LiteralMatcherAvx2, SupportsEveryPossibleFirstByte)
{
    if (!literal_matcher::avx2_available())
    {
        GTEST_SKIP() << "AVX2 is not available";
    }
    vector<string> all_patterns;
    string all_bytes;
    for (unsigned int byte = 0; byte < 256; ++byte)
    {
        SCOPED_TRACE(byte);
        const vector<string> patterns{string(1, static_cast<char>(byte)) + "needle",
            string(1, static_cast<char>(byte)) + "other"};
        const literal_matcher simd(patterns, match_mode::substring, matcher_backend::avx2);
        array<uint8_t, 2> found{};
        simd.find_matches(string(31, ' ') + patterns[0] + string(35, ' ') + patterns[1], found);
        EXPECT_EQ(found, (array<uint8_t, 2>{1, 1}));
        all_patterns.emplace_back(1, static_cast<char>(byte));
        all_bytes.push_back(static_cast<char>(byte));
    }
    const literal_matcher simd(all_patterns, match_mode::substring, matcher_backend::avx2);
    vector<uint8_t> found(256);
    simd.find_matches(all_bytes, found);
    EXPECT_EQ(found, vector<uint8_t>(256, 1));
}

TEST(LiteralMatcherAvx2, DoesNotReadPastTheLastAccessiblePage)
{
    if (!literal_matcher::avx2_available())
    {
        GTEST_SKIP() << "AVX2 is not available";
    }
    const long page = sysconf(_SC_PAGESIZE);
    ASSERT_GT(page, 96);
    void* mapping = mmap(nullptr, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    ASSERT_NE(mapping, MAP_FAILED);
    struct mapping_owner {
        void* data;
        size_t size;
        ~mapping_owner() { munmap(data, size); }
    } owner{mapping, static_cast<size_t>(2 * page)};
    char* end = static_cast<char*>(mapping) + page;
    ASSERT_EQ(mprotect(end, page, PROT_NONE), 0);
    fill(end - 96, end, ' ');
    const string pattern = "timeout";
    copy(pattern.begin(), pattern.end(), end - pattern.size());
    const literal_matcher scalar({pattern, "connection refused"});
    const literal_matcher simd({pattern, "connection refused"}, match_mode::substring, matcher_backend::avx2);
    array<uint8_t, 2> expected{}, found{};
    for (size_t length = 0; length <= 96; ++length)
    {
        SCOPED_TRACE(length);
        const string_view view(end - length, length);
        scalar.find_matches(view, expected);
        simd.find_matches(view, found);
        EXPECT_EQ(found, expected);
        EXPECT_EQ(simd.contains(view), length >= pattern.size());
    }
}
