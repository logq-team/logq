#ifndef LOGQ_LITERAL_MATCHER_H
#define LOGQ_LITERAL_MATCHER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace logq
{
enum class match_mode {
    substring,
    whole_token
};

class literal_matcher {
public:
    explicit literal_matcher(std::vector<std::string> patterns, match_mode mode = match_mode::substring);

    // Each flag corresponds to the pattern at the same index
    // Empty patterns match every line and whole_token uses ASCII letters digits and underscore
    void find_matches(std::string_view text, std::span<std::uint8_t> found) const;

private:
    std::vector<std::string> patterns;
    std::array<std::vector<std::size_t>, 256> candidates;
    std::vector<std::size_t> empty_patterns;
    match_mode mode;
};
}

#endif
