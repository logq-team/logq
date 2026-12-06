#include "overview.h"
#include "file_reader.h"
#include "literal_matcher.h"

#include <cstdint>
#include <string_view>

using std::ifstream;
using std::size_t;
using std::string_view;
using std::streamoff;
using std::uint8_t;

namespace {

bool is_token_char(char ch)
{
    return (ch >= 'A' && ch <= 'Z')
        || (ch >= 'a' && ch <= 'z')
        || (ch >= '0' && ch <= '9')
        || ch == '_';
}

void analyze_line(string_view text, file_info& stats)
{
    bool has_error = false;
    bool has_warn = false;
    size_t position = 0;

    while (position < text.size())
    {
        while (position < text.size() && !is_token_char(text[position]))
        {
            ++position;
        }

        if (position == text.size())
        {
            break;
        }

        const size_t begin = position;

        while (position < text.size() && is_token_char(text[position]))
        {
            ++position;
        }

        const string_view token = text.substr(begin, position - begin);
        if (token == stats.error_str)
        {
            has_error = true;
        }
        else if (token == stats.warn_str || token == stats.warning_str)
        {
            has_warn = true;
        }
    }

    stats.error_counter += has_error;
    stats.warn_counter += has_warn;
}

void analyze_line_matches(string_view text, file_info& stats, const logq::literal_matcher& matcher)
{
    uint8_t found[3] = {};
    matcher.find_matches(text, found);
    stats.error_counter += found[0];
    stats.warn_counter += found[1] || found[2];
}

void analyze_line_candidates(string_view text, file_info& stats)
{
    static const logq::literal_matcher matcher({"ERROR", "WARN", "WARNING"}, logq::match_mode::whole_token);
    analyze_line_matches(text, stats, matcher);
}

void analyze_line_simd(string_view text, file_info& stats)
{
    static const logq::literal_matcher matcher({"ERROR", "WARN", "WARNING"},
        logq::match_mode::whole_token, logq::matcher_backend::avx2);
    analyze_line_matches(text, stats, matcher);
}

using line_analyzer_function = void (*)(string_view, file_info&);

line_analyzer_function select_line_analyzer(overview_analyzer analyzer)
{
    if (analyzer == overview_analyzer::simd)
    {
        return analyze_line_simd;
    }
    return analyzer == overview_analyzer::candidates ? analyze_line_candidates : analyze_line;
}

}

file_info analyze_file(ifstream& file, overview_analyzer analyzer)
{
    file_info stats = {};
    const auto analyze = select_line_analyzer(analyzer);
    const read_stats read = read_file_lines(file, [&stats, analyze](const file_line& line)
    {
        analyze(line.text, stats);
    });
    stats.bytes = read.bytes;
    stats.lines = read.lines;
    return stats;
}

file_info analyze_file_range(ifstream& file, streamoff begin, streamoff end, overview_analyzer analyzer)
{
    file_info stats = {};
    const auto analyze = select_line_analyzer(analyzer);
    const read_stats read = read_file_lines_range(file, begin, end, [&stats, analyze](const file_line& line)
    {
        analyze(line.text, stats);
    });
    stats.bytes = read.bytes;
    stats.lines = read.lines;
    return stats;
}
