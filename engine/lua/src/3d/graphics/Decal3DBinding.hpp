#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/DecalInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::DecalInstance3D> {
    static constexpr const char* kName = "haylen.DecalInstance3D";
    using Storage = haylen::graphics3d::DecalInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `DecalInstance3D` class of `haylen.graphics3d` and holds the functions of a render world that add and remove its decals. A decal keeps its world alive, its properties read and write the world, and a world takes only its own decals.
class Decal3DBinding final {
  public:
    static void install(lua_State* L);

    static int addDecal(lua_State* L);
    static int removeDecal(lua_State* L);
    static int getDecalCount(lua_State* L);

    // Gives a `decal3d` component of a 3D node the decal of a table of options with `graphics3d.setDecal(component, options)`, whose position and rotation come from the node.
    static int setDecal(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 22> kFields{"position", "rotation", "size", "color", "baseColorTexture", "coversColor", "normalTexture", "normalScale", "ormTexture", "metallic", "roughness", "emissiveColor", "emissiveStrength", "emissiveTexture", "region", "maxAngle", "fadeAngle", "maxDistance", "fadeDistance", "layers", "order", "visible"};

    [[nodiscard]] static haylen::graphics3d::RenderWorld3D::DecalOptions readOptions(lua_State* L, int index);

    // The properties of a decal, which read and write one field of its options in its world, and a texture of it, which is `nil` for a decal without one.
    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    template <auto Field> static int getTexture(lua_State* L);
    template <auto Field> static int setTexture(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
