#include "file_reader.h"

#include <stdexcept>
#include <string>

using std::getline;
using std::ifstream;
using std::invalid_argument;
using std::runtime_error;
using std::size_t;
using std::streamoff;
using std::string;

namespace {

void process_line(const string& line, bool has_newline, read_stats& stats, const line_handler& handler)
{
    ++stats.lines;
    // getline removes LF so add it back unless EOF ended the last line
    stats.bytes += line.size() + has_newline;
    const file_line current_line = {line, stats.lines, has_newline};
    handler(current_line);
}

}

read_stats read_file_lines(ifstream& file, const line_handler& handler)
{
    read_stats stats = {};
    string line;
    while (getline(file, line))
    {
        process_line(line, !file.eof(), stats, handler);
    }
    if (file.bad() || !file.eof())
    {
        throw runtime_error("failed to read file");
    }
    return stats;
}

read_stats read_file_lines_range(ifstream& file, streamoff begin, streamoff end, const line_handler& handler)
{
    if (begin < 0 || end < begin)
    {
        throw invalid_argument("invalid file range");
    }
    if (!file.is_open() || file.bad())
    {
        throw runtime_error("failed to read file");
    }

    read_stats stats = {};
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
    while (stats.bytes < bytes_to_cover && getline(file, line))
    {
        // Read the last owned line completely even if it crosses end
        process_line(line, !file.eof(), stats, handler);
    }
    if (file.bad() || (file.fail() && !file.eof()))
    {
        throw runtime_error("failed to read file");
    }
    return stats;
}
