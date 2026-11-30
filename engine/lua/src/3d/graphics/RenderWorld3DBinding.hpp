#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::RenderWorld3D> {
    static constexpr const char* name = "haylen.RenderWorld3D";
    using Storage = std::shared_ptr<haylen::graphics3d::RenderWorld3D>;
};

template <> struct Type<haylen::graphics3d::MeshInstance3D> {
    static constexpr const char* name = "haylen.MeshInstance3D";
    using Storage = haylen::graphics3d::MeshInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `RenderWorld3D` and `MeshInstance3D` classes of `haylen.graphics3d`. An instance keeps its world alive, its properties read and write the world, and a world takes only its own instances.
class RenderWorld3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an empty world with `newRenderWorld()`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kInstanceFields{"mesh", "materials", "transform", "tint", "layers", "visible"};

    [[nodiscard]] static haylen::graphics3d::RenderWorld3D& checkWorld(lua_State* L, int index);

    // The handle of the instance at `index`, which raises an error when it belongs to another world than the one at `world`.
    [[nodiscard]] static haylen::graphics3d::MeshInstance3D checkOwnInstance(lua_State* L, int world, int index);

    // The world of the instance at the index, which stays on the stack while the reference is in use.
    [[nodiscard]] static haylen::graphics3d::RenderWorld3D& pushWorldOf(lua_State* L, int index);

    // Reads the list of materials of the option or the property named `field` at the index.
    [[nodiscard]] static std::vector<haylen::graphics3d::Material3D> readMaterials(lua_State* L, int index, const char* field);

    static int add(lua_State* L);
    static int remove(lua_State* L);
    static int contains(lua_State* L);
    static int setTransforms(lua_State* L);
    static int getSize(lua_State* L);

    // The properties of an instance, which read and write its world through the getter and the setter of the world.
    template <auto Getter> static int getProperty(lua_State* L);
    template <auto Setter, typename Value> static int setProperty(lua_State* L);
    static int getMaterials(lua_State* L);
    static int setMaterials(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
