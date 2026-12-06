#include "grep.h"
#include "log.h"

#include <exception>

using std::exception;
using std::ifstream;
using std::ios;
using std::string_view;
using std::vector;

int main(int argc, char* argv[])
{
    INFO("Sequential grep with OR patterns and at most 2 returned lines without Go or the C API");
    if (argc < 3)
    {
        ERROR("Usage: grep-demo FILE PATTERN [PATTERN ...]");
        return 2;
    }
    vector<string_view> patterns;
    for (int i = 2; i < argc; ++i)
    {
        patterns.push_back(argv[i]);
    }
    ifstream file(argv[1], ios::binary);
    if (!file.is_open())
    {
        ERROR("can't open file: {}", argv[1]);
        return 1;
    }
    try
    {
        const grep_file_result result = grep_file(file, patterns, false, 2);
        INFO("lines = {}, matching_lines = {}", result.lines, result.matching_lines);
        for (const grep_match& match : result.matches)
        {
            INFO("{}: {}", match.line_number, match.text);
        }
        INFO("truncated = {}", result.truncated);
    }
    catch (const exception& error)
    {
        ERROR("{}: {}", argv[1], error.what());
        return 1;
    }
    return 0;
}
