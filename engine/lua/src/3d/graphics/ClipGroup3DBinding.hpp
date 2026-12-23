#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ClipGroup3D> {
    static constexpr const char* kName = "haylen.ClipGroup3D";
    using Storage = haylen::graphics3d::ClipGroup3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ClipGroup3D` class of `haylen.graphics3d` and holds the functions of a render world that add, remove and find its clip groups. A group keeps its world alive, its properties read and write the world, and a world takes only its own groups.
class ClipGroup3DBinding final {
  public:
    static void install(lua_State* L);

    static int addClipGroup(lua_State* L);
    static int removeClipGroup(lua_State* L);
    static int containsClipGroup(lua_State* L);
    static int findClipGroup(lua_State* L);
    static int getClipGroupCount(lua_State* L);

    // Gives a `clipGroup3d` component the material that closes its cuts, or none for `nil`, with `graphics3d.setClipCap(component, material)`.
    static int setClipCap(lua_State* L);

    // The group of a mesh instance, as `instance.clipGroup`.
    static int getInstanceGroup(lua_State* L);
    static int setInstanceGroup(lua_State* L);

    // Adds the `clipGroup` of a part of a render world to its class.
    template <typename Part> static void addProperty(lua::ClassBuilder<Part>& builder) {
        builder.property("clipGroup", &lua::Binding::native<&getPartGroup<Part>>, &lua::Binding::native<&setPartGroup<Part>>);
    }

    // Reads the group at `index` of the world at `world`, or no valid group for `nil`. Throws `std::runtime_error` for a group of another world.
    [[nodiscard]] static haylen::graphics3d::ClipGroup3D readGroup(lua_State* L, int index, int world);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"planes", "mode", "shadows", "cap", "frame", "parent"};

    // Reads the material at `index`, or none for `nil`.
    [[nodiscard]] static std::optional<haylen::graphics3d::Material3D> readCap(lua_State* L, int index);

    static void pushGroup(lua_State* L, haylen::graphics3d::ClipGroup3D group, int world);

    // The group of the part whose object is the first argument. A part that is in no world yet takes the group of any world and keeps the object it was given.
    static void pushPartGroup(lua_State* L, const haylen::graphics3d::RenderWorld3D::Part& part);
    static void takePartGroup(lua_State* L, haylen::graphics3d::RenderWorld3D::Part& part);
    template <typename Part> static int getPartGroup(lua_State* L) {
        pushPartGroup(L, lua::Userdata::check<Part>(L, 1));
        return 1;
    }
    template <typename Part> static int setPartGroup(lua_State* L) {
        takePartGroup(L, lua::Userdata::check<Part>(L, 1));
        return 0;
    }

    // The properties of a group, which read and write one field of its options in its world.
    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    static int getCap(lua_State* L);
    static int setCap(lua_State* L);
    static int getParent(lua_State* L);
    static int setParent(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
