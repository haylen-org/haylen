#pragma once

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::DistanceField3D> {
    static constexpr const char* kName = "haylen.DistanceField3D";
    using Storage = haylen::procedural3d::DistanceField3D;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `DistanceField3D` class of `haylen.procedural3d` and the functions that make fields and turn their surface into meshes.
class DistanceField3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kFieldFields{"width", "height", "depth", "spacing", "origin", "band", "edits"};
    static constexpr std::array<std::string_view, 12> kEditFields{"operation", "shape", "center", "rotation", "size", "rounding", "radius", "height", "tube", "level", "blend", "color"};
    static constexpr std::array<std::string_view, 1> kReliefField{"relief"};
    static constexpr std::array<std::string_view, 3> kReliefFields{"seed", "frequency", "amplitude"};
    static constexpr std::array<std::string_view, 3> kSurfaceFields{"method", "region", "level"};

    // The options of a field and the edits that make its first solid.
    struct Recipe {
        haylen::procedural3d::DistanceField3D::Options options{};
        std::vector<haylen::procedural3d::DistanceField3D::Edit> edits{};

        [[nodiscard]] haylen::procedural3d::DistanceField3D make() const;
    };

    [[nodiscard]] static Recipe readRecipe(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::DistanceField3D::Edit readEdit(lua_State* L, int index);
    [[nodiscard]] static haylen::procedural3d::DistanceField3D::Relief readRelief(lua_State* L, int index);
    [[nodiscard]] static haylen::procedural3d::SurfaceExtraction3D::Options readSurface(lua_State* L, int index, std::span<const std::string_view> extra);

    // Pushes the geometry as a `MeshData3D`, or `nil` without triangles.
    static void pushGeometry(lua_State* L, const haylen::procedural3d::Geometry3D& geometry);
    static void pushField(lua_State* L, const haylen::procedural3d::DistanceField3D& field);

    static int newDistanceField(lua_State* L);
    static int newDistanceFieldAsync(lua_State* L);
    static int surface(lua_State* L);
    static int surfaceAsync(lua_State* L);

    static int apply(lua_State* L);
    static int fill(lua_State* L);
    static int values(lua_State* L);
    static int setValues(lua_State* L);
    static int distanceAt(lua_State* L);
    static int raycast(lua_State* L);
    static int copy(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int depth(lua_State* L);
    static int spacing(lua_State* L);
    static int origin(lua_State* L);
    static int band(lua_State* L);
    static int bounds(lua_State* L);
};

} // namespace haylen::lua::procedural3d
