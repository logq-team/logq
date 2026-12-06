#ifndef LOGQ_FILE_READER_H
#define LOGQ_FILE_READER_H

#include <cstddef>
#include <fstream>
#include <functional>
#include <string_view>

// Text is valid only during the handler call
struct file_line {
    std::string_view text;
    std::size_t number;
    bool has_newline;
};

struct read_stats {
    std::size_t bytes = 0;
    std::size_t lines = 0;
};

using line_handler = std::function<void(const file_line&)>;

read_stats read_file_lines(std::ifstream& file, const line_handler& handler);

// Visit whole lines starting in [begin, end) with local line numbers starting at 1
read_stats read_file_lines_range(
    std::ifstream& file,
    std::streamoff begin,
    std::streamoff end,
    const line_handler& handler
);

#endif
