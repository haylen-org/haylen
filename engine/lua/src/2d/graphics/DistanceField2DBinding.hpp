#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/Occluder.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::DistanceField2D> {
    static constexpr const char* kName = "haylen.DistanceField2D";
    using Storage = std::shared_ptr<haylen::graphics2d::DistanceField2D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `DistanceField2D` class of `haylen.graphics2d`, which measures occluders, circles and boxes into a field that draws with `graphics2d.drawDistanceField` and that particles collide with.
class DistanceField2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a field with `graphics2d.newDistanceField({area, columns, rows})`.
    static int create(lua_State* L);

    // Draws a field with `graphics2d.drawDistanceField(field, {fill, outlineColor, outlineWidth, glowColor, glowRadius, light, shadowColor, softness, layer, depth, ...})`.
    static int draw(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kOptionFields{"area", "columns", "rows"};
    static constexpr std::array<std::string_view, 3> kShapeFields{"occluders", "circles", "boxes"};
    static constexpr std::array<std::string_view, 8> kStyleFields{"fill", "outlineColor", "outlineWidth", "glowColor", "glowRadius", "light", "shadowColor", "softness"};

    // The shapes of a build, which a build on the frame thread reuses so a field that builds every frame allocates nothing once they have grown.
    struct Shapes {
        std::vector<haylen::lighting2d::Occluder> occluders;
        std::size_t occluderCount = 0;
        std::vector<haylen::math::Circle2D> circles;
        std::vector<haylen::math::Rect2D> boxes;

        [[nodiscard]] haylen::graphics2d::DistanceField2D::Shapes view() const noexcept;
    };

    // Reads the table of shapes `{occluders, circles, boxes}` at index into the shapes, whose occluders keep their storage.
    static void readShapes(lua_State* L, int index, Shapes& shapes);

    static void readStyleField(lua_State* L, std::string_view key, haylen::graphics2d::Renderer2D::DistanceFieldStyle& style);

    static int build(lua_State* L);
    static int buildAsync(lua_State* L);
    static void settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, const std::shared_ptr<haylen::graphics2d::DistanceField2D>& field, haylen::core::JobSystem::Result<std::shared_ptr<haylen::graphics2d::DistanceField2D>> result);

    static Shapes scratch;
};

} // namespace haylen::lua::graphics2d
