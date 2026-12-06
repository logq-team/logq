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

enum class matcher_backend {
    scalar,
    avx2
};

class literal_matcher {
public:
    explicit literal_matcher(
        std::vector<std::string> patterns,
        match_mode mode = match_mode::substring,
        matcher_backend backend = matcher_backend::scalar
    );

    static bool avx2_available();
    static matcher_backend best_backend();

    bool contains(std::string_view text) const;

    // Each flag corresponds to the pattern at the same index
    // Empty patterns match every line and whole_token uses ASCII letters digits and underscore
    void find_matches(std::string_view text, std::span<std::uint8_t> found) const;

private:
    bool contains_substring(std::string_view text) const;
    // An empty span means stop at the first match instead of recording flags
    bool check_candidate(std::string_view text, std::size_t position, std::span<std::uint8_t> found) const;
    bool scan_scalar(std::string_view text, std::size_t position, std::span<std::uint8_t> found) const;
    bool scan_avx2(std::string_view text, std::span<std::uint8_t> found) const;

    std::vector<std::string> patterns;
    std::array<std::vector<std::size_t>, 256> candidates;
    std::vector<std::size_t> empty_patterns;
    std::vector<unsigned char> first_bytes;
    match_mode mode;
    matcher_backend backend;
};
}

#endif
