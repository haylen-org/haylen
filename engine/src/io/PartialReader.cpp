#include "io/PartialReader.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace haylen::io {

std::size_t PartialReader::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    if (offset >= size || target.empty()) {
        return 0;
    }

    const auto next = std::ranges::upper_bound(parts, offset, {}, &Part::offset);
    if (next == parts.begin() || offset - std::prev(next)->offset >= std::prev(next)->bytes.size()) {
        throw std::runtime_error("The app reads a part of a file that it left out, since its device does not need it.");
    }

    const Part& part = *std::prev(next);
    const auto start = static_cast<std::size_t>(offset - part.offset);
    const std::size_t count = std::min(target.size(), part.bytes.size() - start);
    std::copy_n(part.bytes.begin() + static_cast<std::ptrdiff_t>(start), count, target.begin());
    return count;
}

} // namespace haylen::io
