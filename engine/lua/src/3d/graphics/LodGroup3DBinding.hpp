#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/LodGroup3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::LodGroup3D> {
    static constexpr const char* kName = "haylen.LodGroup3D";
    using Storage = haylen::graphics3d::LodGroup3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `LodGroup3D` class of `haylen.graphics3d` and holds the functions of a render world that add and remove its groups of levels of detail. A group keeps its world alive, its properties read and write the world, and a world takes only its own groups.
class LodGroup3DBinding final {
  public:
    static void install(lua_State* L);

    static int addLodGroup(lua_State* L);
    static int removeLodGroup(lua_State* L);
    static int containsLodGroup(lua_State* L);
    static int getLodGroupCount(lua_State* L);

    // The group and the level of a mesh instance, as `instance.lodGroup` and `instance.lodGroupLevel`.
    static int getInstanceGroup(lua_State* L);
    static int setInstanceGroup(lua_State* L);
    static int getInstanceLevel(lua_State* L);
    static int setInstanceLevel(lua_State* L);

    // Reads the group at `index` of the world at `world`, or no valid group for `nil`. Throws `std::runtime_error` for a group of another world.
    [[nodiscard]] static haylen::graphics3d::LodGroup3D readGroup(lua_State* L, int index, int world);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"screenSizes", "lodBias", "minLodLevel", "bounds", "lodGroup", "lodGroupLevel"};

    static void pushGroup(lua_State* L, haylen::graphics3d::LodGroup3D group, int world);

    // The properties of a group, which read and write one field of its options in its world.
    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    static int getBounds(lua_State* L);
    static int getGroup(lua_State* L);
    static int setGroup(lua_State* L);
    static int getLodLevel(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
