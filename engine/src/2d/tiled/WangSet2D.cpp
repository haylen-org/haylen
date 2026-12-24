#include "haylen/2d/tiled/WangSet2D.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::tiled {

std::uint8_t WangSet2D::readColor(std::int64_t value, std::string_view set, std::uint32_t tile) {
    if (!std::in_range<std::uint8_t>(value)) {
        throw std::invalid_argument("The Wang set \"" + std::string(set) + "\" gives the tile " + std::to_string(tile) + " the color " + std::to_string(value) + ", which is not a whole number from 0 to 255.");
    }

    return static_cast<std::uint8_t>(value);
}

} // namespace haylen::tiled
