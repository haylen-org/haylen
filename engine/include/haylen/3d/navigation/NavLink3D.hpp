#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// A way across a gap that the mesh does not cover, from `start` to `end`, such as a jump down a ledge, a ladder or a teleporter. Each end joins the mesh within `radius` of it, a link that is not `bidirectional` goes from its start to its end only, and its `area` gives it the cost that a query filter sets for that area. The `kind` tells a crowd how its agents cross it.
struct NavLink3D {
    enum class Kind : std::uint8_t {
        Jump,
        Ladder,
        Teleport,
    };

    math::Vec3 start;
    math::Vec3 end;
    float radius = 0.5F;
    bool bidirectional = true;
    Kind kind = Kind::Jump;
    std::string area = "ground";

    friend bool operator==(const NavLink3D&, const NavLink3D&) = default;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<navigation3d::NavLink3D::Kind> : EnumTable<navigation3d::NavLink3D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"jump", Value::Jump}, {"ladder", Value::Ladder}, {"teleport", Value::Teleport}}};
};

} // namespace haylen::core
