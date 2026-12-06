#include "overview.h"
#include "file_reader.h"

#include <string_view>

using std::ifstream;
using std::size_t;
using std::string_view;
using std::streamoff;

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

}

file_info analyze_file(ifstream& file)
{
    file_info stats = {};
    const read_stats read = read_file_lines(file, [&stats](const file_line& line)
    {
        analyze_line(line.text, stats);
    });
    stats.bytes = read.bytes;
    stats.lines = read.lines;
    return stats;
}

file_info analyze_file_range(ifstream& file, streamoff begin, streamoff end)
{
    file_info stats = {};
    const read_stats read = read_file_lines_range(file, begin, end, [&stats](const file_line& line)
    {
        analyze_line(line.text, stats);
    });
    stats.bytes = read.bytes;
    stats.lines = read.lines;
    return stats;
}
