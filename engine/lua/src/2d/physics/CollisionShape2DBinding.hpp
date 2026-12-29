#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/lua/Options.hpp"

namespace haylen::lua::physics2d {

// Installs the `CollisionShape2D` class of `haylen.physics2d` and the functions of the module that make shapes, and reads the materials, filters and children that bodies and compounds take.
class CollisionShape2DBinding final {
  public:
    // The keys of a material, a filter and a child of a compound, which body options and the options of `addChild` share.
    static constexpr std::array<std::string_view, 6> kMaterialFields{"density", "friction", "restitution", "rollingResistance", "tangentSpeed", "oneWay"};
    static constexpr std::array<std::string_view, 3> kFilterFields{"category", "mask", "group"};
    static constexpr std::array<std::string_view, 3> kPlacementFields{"position", "rotation", "sensor"};

    static void install(lua_State* L);

    // Sets the functions that make shapes on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    static void push(lua_State* L, std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape);
    [[nodiscard]] static const std::shared_ptr<const haylen::physics2d::CollisionShape2D>& check(lua_State* L, int index);

    // Reads the keys of a filter of the options table at the index or of a material over the values given.
    [[nodiscard]] static haylen::physics2d::CollisionFilter2D readFilter(lua_State* L, int index, const lua::Options& fields, haylen::physics2d::CollisionFilter2D filter);
    [[nodiscard]] static haylen::physics2d::PhysicsMaterial2D readMaterial(const lua::Options& fields, haylen::physics2d::PhysicsMaterial2D material);

    // Reads the categories of an option at the index, the name of a category of `physics2d.categories` in `haylen.json`, a whole number of 32 bits or a list of both, which the option `option` of `subject` takes, such as the `mask` of a 2D physics query. Throws `std::invalid_argument` with a sentence that names the option for another value.
    [[nodiscard]] static std::uint32_t readCategories(lua_State* L, int index, std::string_view subject, std::string_view option);

    // Reads the placement of a child from the table at index, and a material or a filter of its own when the table holds any of its keys, whose other keys take their defaults. The table may hold no other keys than these and `extra`.
    [[nodiscard]] static haylen::physics2d::CollisionShape2D::Child readChild(lua_State* L, int index, std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape, std::span<const std::string_view> extra = {});

    // Reads the list of the children of a compound at the index, tables of a shape with the keys of `readChild`.
    [[nodiscard]] static std::vector<haylen::physics2d::CollisionShape2D::Child> readChildren(lua_State* L, int index);

    // Pushes an outline as `{points, closed}`.
    static void pushOutline(lua_State* L, const haylen::physics2d::Body2D::Outline& outline);

  private:
    [[nodiscard]] static std::uint32_t readBits(lua_State* L, int index, std::string_view subject, std::string_view option);
    static constexpr std::array<std::string_view, 2> kChainFields{"loop", "ghosts"};
    static constexpr std::array<std::string_view, 1> kShapeFields{"shape"};

    [[nodiscard]] static bool hasAnyField(lua_State* L, int index, std::span<const std::string_view> names);
    static int make(lua_State* L, haylen::physics2d::CollisionShape2D::Geometry geometry);

    static int newCircle(lua_State* L);
    static int newBox(lua_State* L);
    static int newCapsule(lua_State* L);
    static int newSegment(lua_State* L);
    static int newPolygon(lua_State* L);
    static int newChain(lua_State* L);
    static int newCompound(lua_State* L);
    static void pushChild(lua_State* L, const haylen::physics2d::CollisionShape2D::Child& child);
    static void pushMaterial(lua_State* L, const haylen::physics2d::PhysicsMaterial2D& material);
    static void pushFilter(lua_State* L, const haylen::physics2d::CollisionFilter2D& filter);
    static int getKind(lua_State* L);
    static int getRadius(lua_State* L);
    static int getSize(lua_State* L);
    static int getFirst(lua_State* L);
    static int getSecond(lua_State* L);
    static int getPoints(lua_State* L);
    static int isLoop(lua_State* L);
    static int getGhosts(lua_State* L);
    static int getPieces(lua_State* L);
    static int getChildren(lua_State* L);
};

} // namespace haylen::lua::physics2d
