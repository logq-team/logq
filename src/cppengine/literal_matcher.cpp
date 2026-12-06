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

bool literal_matcher::avx2_available()
{
#if defined(__x86_64__) || defined(__i386__)
    return __builtin_cpu_supports("avx2") != 0;
#else
    return false;
#endif
}

matcher_backend literal_matcher::best_backend()
{
    return avx2_available() ? matcher_backend::avx2 : matcher_backend::scalar;
}

literal_matcher::literal_matcher(vector<string> patterns, match_mode mode, matcher_backend backend)
    : patterns(move(patterns)), mode(mode), backend(backend)
{
    if (backend == matcher_backend::avx2 && !avx2_available())
    {
        throw invalid_argument("AVX2 is not available on this CPU");
    }
    for (size_t i = 0; i < this->patterns.size(); ++i)
    {
        const string& pattern = this->patterns[i];
        if (pattern.empty())
        {
            empty_patterns.push_back(i);
        }
        else
        {
            const unsigned char first = static_cast<unsigned char>(pattern.front());
            if (candidates[first].empty())
            {
                first_bytes.push_back(first);
            }
            candidates[first].push_back(i);
        }
    }
}

bool literal_matcher::contains(string_view text) const
{
    if (!empty_patterns.empty())
    {
        return true;
    }
    if (backend == matcher_backend::avx2 && text.size() >= 32 && !first_bytes.empty())
    {
        return scan_avx2(text, {});
    }
    return mode == match_mode::substring ? contains_substring(text) : scan_scalar(text, 0, {});
}

bool literal_matcher::contains_substring(string_view text) const
{
    for (const string& pattern : patterns)
    {
        if (text.find(pattern) != string_view::npos)
        {
            return true;
        }
    }
    return false;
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
    if (first_bytes.empty())
    {
        return;
    }
    if (backend == matcher_backend::avx2)
    {
        scan_avx2(text, found);
    }
    else
    {
        scan_scalar(text, 0, found);
    }
}

bool literal_matcher::scan_scalar(string_view text, size_t position, span<uint8_t> found) const
{
    for (; position < text.size(); ++position)
    {
        if (!candidates[static_cast<unsigned char>(text[position])].empty() && check_candidate(text, position, found))
        {
            return true;
        }
    }
    return false;
}

bool literal_matcher::check_candidate(string_view text, size_t position, span<uint8_t> found) const
{
    const auto& possible = candidates[static_cast<unsigned char>(text[position])];
    if (mode == match_mode::whole_token && position > 0 && is_token_char(text[position - 1]))
    {
        return false;
    }
    for (size_t id : possible)
    {
        const string& pattern = patterns[id];
        if ((!found.empty() && found[id]) || pattern.size() > text.size() - position)
        {
            continue;
        }
        const size_t end = position + pattern.size();
        if (text.substr(position, pattern.size()) == pattern
            && (mode == match_mode::substring || end == text.size() || !is_token_char(text[end])))
        {
            if (found.empty())
            {
                return true;
            }
            found[id] = true;
        }
    }
    return false;
}
}
