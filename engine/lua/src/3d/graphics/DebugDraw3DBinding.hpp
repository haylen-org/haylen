#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs the `DebugDraw3D` class of `haylen.graphics3d`, a debug drawing of 3D that takes lines, shapes, labels and the objects of 3D in meters: the drawing of a view, which the drawer of `graphics3d.addDebugDrawer` fills during its call, and `graphics3d.debugDraw`, which code fills at any moment for every view.
class DebugDraw3DBinding final {
  public:
    // The drawing that a Lua object reaches: that of a view, which exists only during a call of its drawer, or the one of the renderer, which keeps its lines for their duration.
    struct Target {
        haylen::graphics3d::DebugDraw3D* draw = nullptr;
        bool kept = false;
    };

    static void install(lua_State* L);

    // The drawer of the 3D renderer that calls the Lua function at the index with the object of the drawing of a view, which reaches the drawing only during the call, while the owner at its index lives, or always for an owner index of 0.
    [[nodiscard]] static haylen::graphics3d::Renderer3D::DebugDrawer makeDrawer(lua_State* L, int function, int owner);

    // Pushes the object of the drawing that the renderer keeps, `graphics3d.debugDraw`.
    static void push(lua_State* L, haylen::graphics3d::Renderer3D& renderer);

  private:
    static constexpr std::array<std::string_view, 3> kStyleFields{"thickness", "depthTest", "duration"};
    static constexpr std::array<std::string_view, 2> kBoxFields{"rotation", "transform"};
    static constexpr std::array<std::string_view, 1> kPolylineFields{"closed"};
    static constexpr std::array<std::string_view, 1> kGridFields{"divisions"};
    static constexpr std::array<std::string_view, 2> kPolarGridFields{"rings", "sectors"};
    static constexpr std::array<std::string_view, 2> kCameraFields{"aspect", "distance"};
    static constexpr std::array<std::string_view, 1> kSkeletonFields{"names"};
    static constexpr std::array<std::string_view, 3> kPathFields{"transform", "points", "skeleton"};
    static constexpr std::array<std::string_view, 2> kTreeFields{"transform", "maxDepth"};
    static constexpr std::array<std::string_view, 2> kTextFields{"size", "duration"};

    // The most cells, rings, sectors and points that one call draws, so no number of a script holds a frame up.
    static constexpr int kMaxParts = 10000;

    // The points of the last line through a list of points, which the next one reuses.
    inline static std::vector<haylen::math::Vec3> points;

    [[nodiscard]] static Target& check(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::DebugDraw3D::Style readStyle(const Target& target, const std::optional<lua::Options>& options);
    [[nodiscard]] static haylen::graphics3d::DebugDraw3D::Style readStyle(lua_State* L, const Target& target, int index);
    [[nodiscard]] static float readDuration(const Target& target, const std::optional<lua::Options>& options);

    // Reads an option that counts the parts of a shape, a whole number from the least up to `kMaxParts`.
    static void readCount(const std::optional<lua::Options>& options, const char* field, int least, int& count);

    static int getWorld(lua_State* L);
    static int line(lua_State* L);
    static int box(lua_State* L);
    static int sphere(lua_State* L);
    static int circle(lua_State* L);
    static int capsule(lua_State* L);
    static int cylinder(lua_State* L);
    static int arrow(lua_State* L);
    static int cone(lua_State* L);
    static int polyline(lua_State* L);
    static int axes(lua_State* L);
    static int grid(lua_State* L);
    static int polarGrid(lua_State* L);
    static int plane(lua_State* L);
    static int text(lua_State* L);
    static int shiftOrigin(lua_State* L);

    static int light(lua_State* L);
    static int camera(lua_State* L);
    static int bounds(lua_State* L);
    static int skeleton(lua_State* L);
    static int path(lua_State* L);
    static int normals(lua_State* L);
    static int tangents(lua_State* L);

    // Draws the boxes of the tree of a structure of `haylen.spatial3d`, and returns `false` for a value of another type.
    template <typename Scripted, auto Tree> [[nodiscard]] static bool drawTree(lua_State* L, haylen::graphics3d::DebugDraw3D& draw, const haylen::graphics3d::DebugShapes3D::TreeOptions& options, haylen::math::Color color, const haylen::graphics3d::DebugDraw3D::Style& style);
    static int tree(lua_State* L);
};

} // namespace haylen::lua::graphics3d

namespace haylen::lua {

template <> struct Type<haylen::lua::graphics3d::DebugDraw3DBinding::Target> {
    static constexpr const char* kName = "haylen.DebugDraw3D";
    using Storage = haylen::lua::graphics3d::DebugDraw3DBinding::Target;
};

} // namespace haylen::lua
