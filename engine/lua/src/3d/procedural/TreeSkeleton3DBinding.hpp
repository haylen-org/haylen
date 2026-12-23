#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::TreeSkeleton3D> {
    static constexpr const char* kName = "haylen.TreeSkeleton3D";
    using Storage = std::shared_ptr<haylen::procedural3d::TreeSkeleton3D>;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `TreeSkeleton3D` class of `haylen.procedural3d` and the functions that grow one. A skeleton never changes after it is made, so the jobs that mesh it read it while the app uses it.
class TreeSkeleton3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kRandomFields{"seed", "random"};
    static constexpr std::array<std::string_view, 3> kThicknessFields{"tipRadius", "exponent", "taper"};
    static constexpr std::array<std::string_view, 10> kSystemFields{"axiom", "rules", "rounds", "angle", "step", "lengthScale", "angleVariation", "stepVariation", "bend", "thickness"};
    static constexpr std::array<std::string_view, 2> kRuleFields{"text", "weight"};
    static constexpr std::array<std::string_view, 10> kColonizationFields{"crown", "shape", "pointCount", "points", "root", "segmentLength", "influenceDistance", "killDistance", "lift", "thickness"};
    static constexpr std::array<std::string_view, 3> kTreeFields{"nodes", "leaves", "thickness"};
    static constexpr std::array<std::string_view, 3> kNodeFields{"position", "parent", "radius"};
    static constexpr std::array<std::string_view, 2> kLeafFields{"node", "direction"};
    static constexpr std::array<std::string_view, 4> kMeshFields{"sides", "minRadius", "barkLength", "leaves"};
    static constexpr std::array<std::string_view, 7> kLeavesFields{"size", "spacing", "maxRadius", "tilt", "variation", "cards", "roundness"};
    static constexpr std::array<std::string_view, 1> kSegmentFields{"minRadius"};

    // The options of a crown with the points that they look at, which a job keeps for itself.
    struct Crown {
        haylen::procedural3d::SpaceColonization3D::Options options{};
        std::vector<haylen::math::Vec3> points{};

        [[nodiscard]] haylen::procedural3d::TreeSkeleton3D grow(haylen::math::Random& random) const;
    };

    // Reads the table of the field `thickness` and tells whether the options hold it.
    static bool readThickness(lua_State* L, const lua::Options& fields, haylen::procedural3d::TreeSkeleton3D::Thickness& thickness);
    [[nodiscard]] static haylen::procedural3d::LSystem3D::Options readSystem(lua_State* L, std::span<const std::string_view> extra);

    // Reads the rules of the symbol whose name lies below the value at the top of the stack, a text or a list of texts with weights.
    static void readRule(lua_State* L, std::vector<haylen::procedural3d::LSystem3D::Rule>& rules);
    [[nodiscard]] static Crown readCrown(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::TreeMesher3D::Options readMesh(lua_State* L, std::span<const std::string_view> extra);

    // Turns the number of a node in Lua, which starts at 1, into its place.
    [[nodiscard]] static std::uint32_t toPlace(lua_Integer number, std::string_view field);
    static int pushTree(lua_State* L, haylen::procedural3d::TreeSkeleton3D tree);

    static int newTreeSkeleton(lua_State* L);
    static int lSystem(lua_State* L);
    static int lSystemAsync(lua_State* L);
    static int spaceColonization(lua_State* L);
    static int spaceColonizationAsync(lua_State* L);
    static int mesh(lua_State* L);
    static int meshAsync(lua_State* L);
    static int segments(lua_State* L);
    static int nodeCount(lua_State* L);
    static int leafCount(lua_State* L);
    static int box(lua_State* L);
};

} // namespace haylen::lua::procedural3d
