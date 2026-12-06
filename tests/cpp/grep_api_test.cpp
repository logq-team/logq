#include "lq_grep.h"
#include "temporary_file.h"
#include "file_tasks.h"

#include <gtest/gtest.h>
#include <algorithm>
#include <string_view>
#include <stdexcept>

using std::min;
using std::runtime_error;
using std::size_t;
using std::string;
using std::string_view;
using std::uint64_t;

namespace {

class grep_api_test : public ::testing::Test {
protected:
    temporary_file first;
    temporary_file second;
    lq_grep_result result = {};
    lq_grep_result parallel = {};
    const lq_pattern patterns[2] = {{"ERROR", 5}, {"timeout", 7}};

    void TearDown() override
    {
        lq_grep_free(&result);
        lq_grep_free(&parallel);
    }
};

TEST_F(grep_api_test, PreservesOrderAndGlobalLimit)
{
    first.write("INFO\nERROR timeout\r\nERROR again\n");
    second.write("timeout retry\nINFO\n");
    const char* paths[] = {first.path.c_str(), second.path.c_str()};
    for (uint32_t workers : {1, 4})
    {
        for (uint64_t limit : {1, 2, 3, 4})
        {
            SCOPED_TRACE(limit);
            SCOPED_TRACE(workers);
            const lq_grep_request request = {paths, 2, patterns, 2, workers, limit, 0};
            ASSERT_EQ(lq_grep(&request, &result), LQ_CALL_OK);
            ASSERT_EQ(result.file_count, 2);
            EXPECT_EQ(result.files[0].lines, 3);
            EXPECT_EQ(result.files[0].matching_lines, 2);
            EXPECT_EQ(result.files[1].lines, 2);
            EXPECT_EQ(result.files[1].matching_lines, 1);
            ASSERT_EQ(result.match_count, min<uint64_t>(limit, 3));
            EXPECT_EQ(result.truncated, limit < 3);
            const size_t indexes[] = {0, 0, 1};
            const uint64_t numbers[] = {2, 3, 1};
            const string_view texts[] = {"ERROR timeout\r", "ERROR again", "timeout retry"};
            for (size_t i = 0; i < result.match_count; ++i)
            {
                EXPECT_EQ(result.matches[i].file_index, indexes[i]);
                EXPECT_EQ(result.matches[i].line_number, numbers[i]);
                EXPECT_EQ(string_view(result.matches[i].text, result.matches[i].length), texts[i]);
            }
            lq_grep_free(&result);
            EXPECT_EQ(result.internal, nullptr);
            EXPECT_EQ(result.matches, nullptr);
            EXPECT_EQ(result.file_count, 0);
            lq_grep_free(&result);
        }
    }
    lq_grep_free(nullptr);
}

TEST_F(grep_api_test, ContinuesAfterFileErrors)
{
    first.write("ERROR\n");
    second.write("timeout\n");
    const string missing = first.path + ".missing";
    const char* paths[] = {missing.c_str(), "/tmp", first.path.c_str(), second.path.c_str()};
    for (uint32_t workers : {1, 4})
    {
        SCOPED_TRACE(workers);
        const lq_grep_request request = {paths, 4, patterns, 2, workers, 1, 0};
        ASSERT_EQ(lq_grep(&request, &result), LQ_CALL_OK);
        ASSERT_EQ(result.file_count, 4);
        EXPECT_EQ(result.files[0].status, LQ_FILE_OPEN_ERROR);
        EXPECT_EQ(result.files[1].status, LQ_FILE_READ_ERROR);
        for (size_t i : {0, 1})
        {
            EXPECT_EQ(result.files[i].lines, 0);
            EXPECT_EQ(result.files[i].matching_lines, 0);
        }
        EXPECT_EQ(result.files[2].status, LQ_FILE_OK);
        EXPECT_EQ(result.files[3].matching_lines, 1);
        ASSERT_EQ(result.match_count, 1);
        EXPECT_EQ(result.matches[0].file_index, 2);
        EXPECT_TRUE(result.truncated);
        lq_grep_free(&result);
    }
}

TEST_F(grep_api_test, ValidatesEvenWhenPathsAreEmpty)
{
    lq_grep_request request = {nullptr, 0, patterns, 2, 1, 1, 0};
    ASSERT_EQ(lq_grep(&request, &result), LQ_CALL_OK);
    EXPECT_EQ(result.file_count, 0);
    EXPECT_EQ(result.match_count, 0);
    lq_grep_free(&result);
    EXPECT_EQ(lq_grep(nullptr, &result), LQ_CALL_INVALID_ARGUMENT);
    EXPECT_EQ(lq_grep(&request, nullptr), LQ_CALL_INVALID_ARGUMENT);

    const auto rejects = [&](lq_grep_request invalid)
    {
        EXPECT_EQ(lq_grep(&invalid, &result), LQ_CALL_INVALID_ARGUMENT);
        EXPECT_EQ(result.internal, nullptr);
        EXPECT_EQ(result.file_count, 0);
        EXPECT_EQ(result.match_count, 0);
    };
    auto invalid = request;
    invalid.workers = 0;
    rejects(invalid);
    invalid = request;
    invalid.max_matches = 0;
    rejects(invalid);
    invalid = request;
    invalid.count_only = 2;
    rejects(invalid);
    invalid = request;
    invalid.pattern_count = 0;
    rejects(invalid);
    invalid = request;
    invalid.patterns = nullptr;
    rejects(invalid);
    const lq_pattern bad_patterns[] = {{nullptr, 1}, {"\n", 1}};
    for (const lq_pattern& pattern : bad_patterns)
    {
        invalid = request;
        invalid.patterns = &pattern;
        invalid.pattern_count = 1;
        rejects(invalid);
    }
    invalid = request;
    invalid.file_count = 1;
    rejects(invalid);
    const char* null_path = nullptr;
    invalid.paths = &null_path;
    rejects(invalid);
    const lq_pattern empty = {nullptr, 0};
    request.patterns = &empty;
    request.pattern_count = 1;
    request.max_matches = 0;
    request.count_only = 1;
    EXPECT_EQ(lq_grep(&request, &result), LQ_CALL_OK);
}

TEST_F(grep_api_test, ParallelRangesMatchSequential)
{
    string content = "INFO\n";
    content.reserve(9 * 1024 * 1024);
    for (size_t i = 0; i < 2048; ++i)
    {
        string line(4095, 'x');
        if (i % 128 == 0 || i == 2047)
        {
            line.replace(4090, 5, "ERROR");
        }
        content += line + '\n';
    }
    // The last ERROR above straddles the 8 MiB boundary
    content += "timeout\nERROR\n";
    first.write(content);
    second.write("ERROR side\n");
    const string missing = first.path + ".missing";
    const char* paths[] = {first.path.c_str(), missing.c_str(), second.path.c_str(), first.path.c_str()};
    for (bool count_only : {false, true})
    {
        for (uint64_t limit : {18, 40})
        {
            lq_grep_request request = {paths, 4, patterns, 2, 1, limit, count_only};
            ASSERT_EQ(lq_grep(&request, &result), LQ_CALL_OK);
            ASSERT_EQ(result.file_count, 4);
            EXPECT_EQ(result.files[0].lines, 2051);
            EXPECT_EQ(result.files[0].matching_lines, 19);
            if (!count_only && limit == 18)
            {
                ASSERT_EQ(result.match_count, 18);
                EXPECT_EQ(result.matches[17].line_number, 2050);
                EXPECT_EQ(string_view(result.matches[17].text, result.matches[17].length), "timeout");
            }
            for (uint32_t workers : {2, 4})
            {
                SCOPED_TRACE(workers);
                SCOPED_TRACE(count_only);
                SCOPED_TRACE(limit);
                request.workers = workers;
                ASSERT_EQ(lq_grep(&request, &parallel), LQ_CALL_OK);
                ASSERT_EQ(parallel.file_count, result.file_count);
                ASSERT_EQ(parallel.match_count, result.match_count);
                EXPECT_EQ(parallel.truncated, result.truncated);
                for (size_t i = 0; i < result.file_count; ++i)
                {
                    EXPECT_EQ(parallel.files[i].lines, result.files[i].lines);
                    EXPECT_EQ(parallel.files[i].matching_lines, result.files[i].matching_lines);
                    EXPECT_EQ(parallel.files[i].status, result.files[i].status);
                }
                for (size_t i = 0; i < result.match_count; ++i)
                {
                    EXPECT_EQ(parallel.matches[i].file_index, result.matches[i].file_index);
                    EXPECT_EQ(parallel.matches[i].line_number, result.matches[i].line_number);
                    EXPECT_EQ(string_view(parallel.matches[i].text, parallel.matches[i].length),
                        string_view(result.matches[i].text, result.matches[i].length));
                }
                lq_grep_free(&parallel);
            }
            lq_grep_free(&result);
        }
    }
}

TEST(file_tasks_test, RethrowsFailuresOnCallingThread)
{
    const file_task tasks[] = {{0, 0, 0, true}, {1, 0, 0, true}};
    EXPECT_THROW(run_file_tasks(tasks, 2, [](size_t, const file_task&)
    {
        throw runtime_error("task failed");
    }), runtime_error);
}

}
