#include "core/stitch.hpp"
#include <algorithm>
namespace capsnag {
std::size_t uniqueVerticalOverlap(const std::vector<std::uint64_t>& previous,
                                  const std::vector<std::uint64_t>& next,
                                  std::size_t minRows) noexcept {
    if (minRows == 0 || next.size() < 2 || previous.size() < minRows)
        return 0;
    const auto maxRows = std::min(previous.size(), next.size() - 1);
    std::size_t match = 0;
    for (auto overlap = minRows; overlap <= maxRows; ++overlap) {
        if (std::equal(previous.end() - overlap, previous.end(), next.begin())) {
            if (match != 0) return 0;
            match = overlap;
        }
    }
    return match;
}
}
