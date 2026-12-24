#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::navigation3d {

// A world of a plugin, a level floor at a height without an end, which the arc of a teleport meets.
struct FloorWorld final {
    // Casts the segments of an arc, which the option `below` lowers the floor for.
    class Segments final {
      public:
        static constexpr std::array<std::string_view, 1> kFilterFields{"below"};

        Segments(lua_State* L, const FloorWorld& world, int options) : height(world.height) {
            float below = 0.0F;
            if (options != 0) {
                lua::Options::unchecked(L, options).read("below", below);
            }
            height -= below;
        }

        [[nodiscard]] std::optional<haylen::math::RayHit3D> operator()(const haylen::math::Ray3D& segment) const {
            const float distance = (height - segment.origin.y) / segment.direction.y;
            if (!(distance >= 0.0F && distance <= segment.length)) {
                return std::nullopt;
            }
            return haylen::math::RayHit3D{.point = segment.at(distance), .normal = haylen::math::Vec3::up(), .distance = distance, .fraction = segment.fractionAt(distance)};
        }

      private:
        float height;
    };

    float height = 0.0F;
};

} // namespace haylen::lua::navigation3d

namespace haylen::lua {

template <> struct Type<navigation3d::FloorWorld> {
    static constexpr const char* kName = "test.FloorWorld";
    using Storage = navigation3d::FloorWorld;
};

} // namespace haylen::lua
