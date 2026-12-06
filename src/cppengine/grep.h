#ifndef LOGQ_GREP_H
#define LOGQ_GREP_H

#include <cstdint>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct grep_match {
    std::uint64_t line_number;
    std::string text;
};

struct grep_file_result {
    std::uint64_t lines = 0;
    std::uint64_t matching_lines = 0;
    std::vector<grep_match> matches;
    bool truncated = false;
};

// match_limit is this file's share of the request's remaining text budget
grep_file_result grep_file(
    std::ifstream& file,
    std::span<const std::string_view> patterns,
    bool count_only,
    std::uint64_t match_limit
);

// Match line numbers are local to the range
grep_file_result grep_file_range(
    std::ifstream& file,
    std::streamoff begin,
    std::streamoff end,
    std::span<const std::string_view> patterns,
    bool count_only,
    std::uint64_t match_limit
);

#endif
