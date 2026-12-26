#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace capsnag {
// Returns zero for no unique overlap. Rows must use the same width and layout.
std::size_t uniqueVerticalOverlap(const std::vector<std::uint64_t>& previous,
                                  const std::vector<std::uint64_t>& next,
                                  std::size_t minRows) noexcept;
}
