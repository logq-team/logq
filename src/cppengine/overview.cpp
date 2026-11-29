#include "overview.h"
#include "literal_matcher.h"

#include <cstdint>
#include <stdexcept>
#include <string_view>

using std::getline;
using std::ifstream;
using std::invalid_argument;
using std::runtime_error;
using std::size_t;
using std::string;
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

void analyze_line(string_view text, bool has_newline, file_info& stats)
{
    ++stats.lines;
    stats.bytes += text.size();
    // getline removes LF so add it back unless EOF ended the last line
    if (has_newline)
    {
        ++stats.bytes;
    }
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

void analyze_line_matches(string_view text, bool has_newline, file_info& stats, const logq::literal_matcher& matcher)
{
    ++stats.lines;
    stats.bytes += text.size() + has_newline;
    uint8_t found[3] = {};
    matcher.find_matches(text, found);
    stats.error_counter += found[0];
    stats.warn_counter += found[1] || found[2];
}

void analyze_line_candidates(string_view text, bool has_newline, file_info& stats)
{
    static const logq::literal_matcher matcher({"ERROR", "WARN", "WARNING"}, logq::match_mode::whole_token);
    analyze_line_matches(text, has_newline, stats, matcher);
}

void analyze_line_simd(string_view text, bool has_newline, file_info& stats)
{
    static const logq::literal_matcher matcher({"ERROR", "WARN", "WARNING"},
        logq::match_mode::whole_token, logq::matcher_backend::avx2);
    analyze_line_matches(text, has_newline, stats, matcher);
}

using line_analyzer_function = void (*)(string_view, bool, file_info&);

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
    string line;
    const line_analyzer_function analyze = select_line_analyzer(analyzer);
    while (getline(file, line))
    {
        analyze(line, !file.eof(), stats);
    }
    if (file.bad() || !file.eof())
    {
        throw runtime_error("failed to read file");
    }
    return stats;
}

file_info analyze_file_range(ifstream& file, streamoff begin, streamoff end, overview_analyzer analyzer)
{
    if (begin < 0 || end < begin)
    {
        throw invalid_argument("invalid file range");
    }
    if (!file.is_open() || file.bad())
    {
        throw runtime_error("failed to read file");
    }

    file_info stats = {};
    if (begin == end)
    {
        return stats;
    }

    file.clear();
    file.seekg(begin == 0 ? 0 : begin - 1);
    if (!file)
    {
        throw runtime_error("failed to seek file");
    }

    // Skip the partial first line because it belongs to an earlier range
    if (begin > 0)
    {
        char previous = 0;
        if (file.get(previous) && previous != '\n')
        {
            // Stop at end when no new line can belong to this range
            file.ignore(end - begin, '\n');
        }
    }
    if (file.bad() || (file.fail() && !file.eof()))
    {
        throw runtime_error("failed to read file");
    }
    if (file.eof())
    {
        return stats;
    }

    const streamoff position = file.tellg();
    if (position < 0)
    {
        throw runtime_error("failed to seek file");
    }
    if (position >= end)
    {
        return stats;
    }

    const size_t bytes_to_cover = static_cast<size_t>(end - position);
    string line;
    const line_analyzer_function analyze = select_line_analyzer(analyzer);
    while (stats.bytes < bytes_to_cover && getline(file, line))
    {
        // Read the last owned line completely even if it crosses end
        analyze(line, !file.eof(), stats);
    }
    if (file.bad() || (file.fail() && !file.eof()))
    {
        throw runtime_error("failed to read file");
    }
    return stats;
}
