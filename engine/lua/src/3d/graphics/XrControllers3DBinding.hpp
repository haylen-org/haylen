#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/XrControllers3D.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::XrControllers3D> {
    static constexpr const char* kName = "haylen.XrControllers3D";
    using Storage = std::shared_ptr<haylen::graphics3d::XrControllers3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `XrControllers3D` class of `haylen.graphics3d`, which shows the controllers and the rays of the sources of input of an XR session in a render world, casts their rays into its pickable meshes and tells listeners what the rays point at and press.
class XrControllers3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates the controllers of a render world with `newXrControllers(world, [options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kFields{"models", "beams", "rayLength", "rayLayers", "layers", "color", "activeColor", "beamColor"};

    // The state of the Lua call that updates the controllers, where the listeners of the rays run and raise their errors to it.
    inline static lua_State* updating = nullptr;

    static int update(lua_State* L);
    static int on(lua_State* L);
    static void notify(const lua::Owners::Function& function, const lua::Reference& world, lua_State* main, const haylen::graphics3d::XrControllers3D::RayEvent& event);
    static void pushEvent(lua_State* L, const haylen::graphics3d::XrControllers3D::RayEvent& event, const lua::Reference& world);
    static int rays(lua_State* L);
    static int models(lua_State* L);
    static int setModels(lua_State* L);
    static int beams(lua_State* L);
    static int setBeams(lua_State* L);
    static int rayLength(lua_State* L);
    static int setRayLength(lua_State* L);
};

} // namespace haylen::lua::graphics3d
