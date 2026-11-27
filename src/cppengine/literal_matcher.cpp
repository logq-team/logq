#include "literal_matcher.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

using std::fill;
using std::invalid_argument;
using std::move;
using std::size_t;
using std::span;
using std::string;
using std::uint8_t;
using std::string_view;
using std::vector;

namespace logq
{
namespace
{
bool is_token_char(char ch)
{
    return (ch >= 'A' && ch <= 'Z')
        || (ch >= 'a' && ch <= 'z')
        || (ch >= '0' && ch <= '9')
        || ch == '_';
}
}

literal_matcher::literal_matcher(vector<string> patterns, match_mode mode)
    : patterns(move(patterns)), mode(mode)
{
    for (size_t i = 0; i < this->patterns.size(); ++i)
    {
        const string& pattern = this->patterns[i];
        if (pattern.empty())
        {
            empty_patterns.push_back(i);
        }
        else
        {
            candidates[static_cast<unsigned char>(pattern.front())].push_back(i);
        }
    }
}

void literal_matcher::find_matches(string_view text, span<uint8_t> found) const
{
    if (found.size() != patterns.size())
    {
        throw invalid_argument("match flag count must equal pattern count");
    }
    fill(found.begin(), found.end(), false);
    for (size_t id : empty_patterns)
    {
        found[id] = true;
    }

    for (size_t position = 0; position < text.size(); ++position)
    {
        const auto& possible = candidates[static_cast<unsigned char>(text[position])];
        if (possible.empty())
        {
            continue;
        }
        if (mode == match_mode::whole_token && position > 0 && is_token_char(text[position - 1]))
        {
            continue;
        }
        for (size_t id : possible)
        {
            const string& pattern = patterns[id];
            if (found[id] || pattern.size() > text.size() - position)
            {
                continue;
            }
            const size_t end = position + pattern.size();
            if (text.substr(position, pattern.size()) == pattern
                && (mode == match_mode::substring || end == text.size() || !is_token_char(text[end])))
            {
                found[id] = true;
            }
        }
    }
}
}
