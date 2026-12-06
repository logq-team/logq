#include "grep.h"
#include "file_reader.h"

using logq::literal_matcher;
using std::ifstream;
using std::string;
using std::streamoff;
using std::uint64_t;

namespace {

void collect_line(
    const file_line& line,
    const literal_matcher& matcher,
    bool count_only,
    uint64_t match_limit,
    grep_file_result& result
)
{
    if (!matcher.contains(line.text))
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

grep_file_result grep_file(ifstream& file, const literal_matcher& matcher, bool count_only, uint64_t match_limit)
{
    grep_file_result result = {};
    const read_stats read = read_file_lines(file, [&](const file_line& line)
    {
        collect_line(line, matcher, count_only, match_limit, result);
    });
    result.lines = read.lines;
    return result;
}

grep_file_result grep_file_range(
    ifstream& file,
    streamoff begin,
    streamoff end,
    const literal_matcher& matcher,
    bool count_only,
    uint64_t match_limit
)
{
    grep_file_result result = {};
    const read_stats read = read_file_lines_range(file, begin, end, [&](const file_line& line)
    {
        collect_line(line, matcher, count_only, match_limit, result);
    });
    result.lines = read.lines;
    return result;
}
