#include "grep.h"
#include "temporary_file.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <utility>

using logq::literal_matcher;
using std::ifstream;
using std::ios;
using std::min;
using std::move;
using std::size_t;
using std::string;
using std::string_view;
using std::streamoff;
using std::uint64_t;
using std::vector;

namespace {

class grep_test : public ::testing::Test {
protected:
    temporary_file input;
};

TEST_F(grep_test, MatchesLiteralPatternsOncePerLine)
{
    input.write("INFO\nERROR timeout\r\nERROR ERROR\nERROR_CODE\nerror");
    ifstream file(input.path, ios::binary);
    const literal_matcher matcher({"ERROR", "timeout", "ERROR"});
    const grep_file_result result = grep_file(file, matcher, false, 10);

    EXPECT_EQ(result.lines, 5);
    EXPECT_EQ(result.matching_lines, 3);
    EXPECT_FALSE(result.truncated);
    ASSERT_EQ(result.matches.size(), 3);
    const string_view texts[] = {"ERROR timeout\r", "ERROR ERROR", "ERROR_CODE"};
    for (size_t i = 0; i < result.matches.size(); ++i)
    {
        EXPECT_EQ(result.matches[i].line_number, i + 2);
        EXPECT_EQ(result.matches[i].text, texts[i]);
    }
}

TEST_F(grep_test, LimitsTextWithoutStoppingCounts)
{
    input.write("ERROR\nERROR\nERROR");
    const literal_matcher matcher({"ERROR"});
    for (uint64_t limit : {0, 1, 3, 4})
    {
        SCOPED_TRACE(limit);
        ifstream file(input.path, ios::binary);
        const grep_file_result result = grep_file(file, matcher, false, limit);

        EXPECT_EQ(result.lines, 3);
        EXPECT_EQ(result.matching_lines, 3);
        ASSERT_EQ(result.matches.size(), min<uint64_t>(limit, 3));
        EXPECT_EQ(result.truncated, limit < 3);
        for (size_t i = 0; i < result.matches.size(); ++i)
        {
            EXPECT_EQ(result.matches[i].line_number, i + 1);
            EXPECT_EQ(result.matches[i].text, "ERROR");
        }
    }
}

TEST_F(grep_test, CountOnlyDoesNotCollectText)
{
    input.write("ERROR\nINFO\nERROR");
    ifstream file(input.path, ios::binary);
    const literal_matcher matcher({"ERROR"});
    const grep_file_result result = grep_file(file, matcher, true, 0);

    EXPECT_EQ(result.lines, 3);
    EXPECT_EQ(result.matching_lines, 2);
    EXPECT_TRUE(result.matches.empty());
    EXPECT_FALSE(result.truncated);
}

TEST_F(grep_test, HandlesEmptyPatternsAndBinaryText)
{
    const struct {
        string content;
        string pattern;
        vector<string> texts;
        uint64_t lines;
    } cases[] = {
        {"", "", {}, 0},
        {"\n", "", {""}, 1},
        {"\nWARN", "", {"", "WARN"}, 2},
        {string("A\0B\r\n", 5), string("\0B", 2), {string("A\0B\r", 4)}, 1},
        {"INFO\nОШИБКА", "ОШИБКА", {"ОШИБКА"}, 2},
        {string(20000, 'x') + "ERROR", "ERROR", {string(20000, 'x') + "ERROR"}, 1}
    };
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.pattern);
        input.write(test.content);
        ifstream file(input.path, ios::binary);
        const literal_matcher matcher({string(test.pattern)});
        const grep_file_result result = grep_file(file, matcher, false, 10);

        EXPECT_EQ(result.lines, test.lines);
        EXPECT_EQ(result.matching_lines, test.texts.size());
        EXPECT_FALSE(result.truncated);
        ASSERT_EQ(result.matches.size(), test.texts.size());
        for (size_t i = 0; i < result.matches.size(); ++i)
        {
            EXPECT_EQ(result.matches[i].text, test.texts[i]);
        }
    }
}

TEST_F(grep_test, AdjacentRangesPreserveMatches)
{
    const string content = "Привет\r\nERROR timeout\nERROR";
    input.write(content);
    const literal_matcher matcher({"ERROR", "timeout"});
    const streamoff length = static_cast<streamoff>(content.size());
    ifstream file(input.path, ios::binary);
    for (streamoff split = 0; split <= length; ++split)
    {
        SCOPED_TRACE(split);
        const auto left = grep_file_range(file, 0, split, matcher, false, 10);
        const auto right = grep_file_range(file, split, length, matcher, false, 10);
        vector<grep_match> matches = left.matches;
        for (auto match : right.matches)
        {
            match.line_number += left.lines;
            matches.push_back(move(match));
        }
        EXPECT_EQ(left.lines + right.lines, 3);
        EXPECT_EQ(left.matching_lines + right.matching_lines, 2);
        ASSERT_EQ(matches.size(), 2);
        EXPECT_EQ(matches[0].line_number, 2);
        EXPECT_EQ(matches[0].text, "ERROR timeout");
        EXPECT_EQ(matches[1].line_number, 3);
        EXPECT_EQ(matches[1].text, "ERROR");
    }
}

}
