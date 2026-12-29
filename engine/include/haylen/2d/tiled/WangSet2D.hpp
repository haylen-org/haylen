#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::tiled {

// A terrain set of a tileset, which the Tiled terrain brush paints with.
struct WangSet2D {
    // Whether the colors of the tiles meet at their corners, at their edges or at both.
    enum class Kind : std::uint8_t {
        Corner,
        Edge,
        Mixed,
    };

    struct Color {
        std::string name;
        std::string type{};
        math::Color color{};
        std::int32_t tile = -1;
        float probability = 1.0F;
        Properties2D properties{};
    };

    struct Tile {
        std::uint32_t tileId = 0;
        std::array<std::uint8_t, 8> wangId{};
    };

    // Reads one of the eight colors of a tile of the set, a whole number from 0 to 255, and throws `std::invalid_argument` naming the set and the tile for any other number.
    [[nodiscard]] static std::uint8_t readColor(std::int64_t value, std::string_view set, std::uint32_t tile);

    std::string name{};
    std::string type{};
    Kind kind = Kind::Corner;
    std::int32_t tile = -1;
    std::vector<Color> colors{};
    std::vector<Tile> tiles{};
    Properties2D properties{};
};

} // namespace haylen::tiled

namespace haylen::core {

template <> struct EnumNames<haylen::tiled::WangSet2D::Kind> : EnumTable<haylen::tiled::WangSet2D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"corner", Value::Corner}, {"edge", Value::Edge}, {"mixed", Value::Mixed}}};
};

} // namespace haylen::core
