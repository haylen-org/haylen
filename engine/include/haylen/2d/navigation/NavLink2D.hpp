#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// A way across a gap that the mesh does not cover, from `start` to `end`, such as a jump over a river, a ladder or a teleporter. Each end joins the mesh within `radius` of it, a link that is not `bidirectional` goes from its start to its end only, and its `area` gives it the cost that a query filter sets for that area. The `kind` tells a crowd how its agents cross it.
struct NavLink2D {
    enum class Kind : std::uint8_t {
        Jump,
        Ladder,
        Teleport,
    };

    math::Vec2 start;
    math::Vec2 end;
    float radius = 16.0F;
    bool bidirectional = true;
    Kind kind = Kind::Jump;
    std::string area = "ground";

    friend bool operator==(const NavLink2D&, const NavLink2D&) = default;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<navigation2d::NavLink2D::Kind> : EnumTable<navigation2d::NavLink2D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"jump", Value::Jump}, {"ladder", Value::Ladder}, {"teleport", Value::Teleport}}};
};

} // namespace haylen::core
