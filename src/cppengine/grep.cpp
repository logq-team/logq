#include "grep.h"
#include "file_reader.h"

using std::ifstream;
using std::span;
using std::string;
using std::string_view;
using std::streamoff;
using std::uint64_t;

namespace {

bool matches_any(string_view text, span<const string_view> patterns)
{
    for (string_view pattern : patterns)
    {
        if (text.find(pattern) != string_view::npos)
        {
            return true;
        }
    }
    return false;
}

void collect_line(
    const file_line& line,
    span<const string_view> patterns,
    bool count_only,
    uint64_t match_limit,
    grep_file_result& result
)
{
    if (!matches_any(line.text, patterns))
    {
        return;
    }
    ++result.matching_lines;
    if (count_only)
    {
        return;
    }
    if (result.matches.size() < match_limit)
    {
        result.matches.push_back({line.number, string(line.text)});
    }
    else
    {
        result.truncated = true;
    }
}

}

grep_file_result grep_file(ifstream& file, span<const string_view> patterns, bool count_only, uint64_t match_limit)
{
    grep_file_result result = {};
    const read_stats read = read_file_lines(file, [&](const file_line& line)
    {
        collect_line(line, patterns, count_only, match_limit, result);
    });
    result.lines = read.lines;
    return result;
}

grep_file_result grep_file_range(
    ifstream& file,
    streamoff begin,
    streamoff end,
    span<const string_view> patterns,
    bool count_only,
    uint64_t match_limit
)
{
    grep_file_result result = {};
    const read_stats read = read_file_lines_range(file, begin, end, [&](const file_line& line)
    {
        collect_line(line, patterns, count_only, match_limit, result);
    });
    result.lines = read.lines;
    return result;
}
