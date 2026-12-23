#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"

struct lua_State;

namespace haylen::lua::graphics2d {

// Installs the `PolygonShape2D` class of `haylen.graphics2d`, a rounded polygon or the morph between two, whose progress tweens animate.
class PolygonShape2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a polygon with `graphics2d.newPolygon({kind, points, innerRadius, rounding, innerRounding, smoothing, rotation, vertices})`.
    static int create(lua_State* L);

    // Creates a morph with `graphics2d.newMorph(start, finish)`, each a table of `newPolygon` or a shape, where a shape that morphs itself counts as the outline it shows then.
    static int createMorph(lua_State* L);

    // Returns the shape at the index, which a table of `newPolygon` makes. Throws `std::invalid_argument` for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics2d::PolygonShape2D> read(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 8> kFields{"kind", "points", "innerRadius", "rounding", "innerRounding", "smoothing", "rotation", "vertices"};
    static constexpr std::array<std::string_view, 4> kVertexFields{"x", "y", "rounding", "smoothing"};

    [[nodiscard]] static haylen::math::RoundedPolygon2D readPolygon(lua_State* L, int index);
    static void readVertices(lua_State* L, haylen::math::RoundedPolygon2D::Description& description);

    static int contains(lua_State* L);
    static int trace(lua_State* L);
    static int isMorph(lua_State* L);
};

} // namespace haylen::lua::graphics2d
