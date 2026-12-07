#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace zith::support {

/// Levenshtein edit distance between two strings.
///
/// Shared by the CLI's "did you mean" command suggestion (`cli/options.cpp`)
/// and the sema's heuristic engine (`sema/heuristic-engine.cpp`), which had
/// drifted copies of the same algorithm. Kept `std::vector`-backed because
/// neither call site has an arena in scope and the inputs are short.
inline std::size_t levenshteinDistance(std::string_view a, std::string_view b) {
    const std::size_t n = a.size();
    const std::size_t m = b.size();
    if (n == 0)
        return m;
    if (m == 0)
        return n;

    std::vector<std::size_t> prev(m + 1);
    std::vector<std::size_t> curr(m + 1);
    for (std::size_t j = 0; j <= m; ++j)
        prev[j] = j;
    for (std::size_t i = 1; i <= n; ++i) {
        curr[0] = i;
        for (std::size_t j = 1; j <= m; ++j) {
            const std::size_t cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            curr[j]                = std::min({prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost});
        }
        std::swap(prev, curr);
    }
    return prev[m];
}

} // namespace zith::support
