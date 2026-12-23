#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/AntialiasingMaterial3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::AntialiasingMaterial3D> {
    static constexpr const char* kName = "haylen.AntialiasingMaterial3D";
    using Storage = std::shared_ptr<haylen::graphics3d::AntialiasingMaterial3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `AntialiasingMaterial3D` class of `haylen.graphics3d`, a shader of the app that smooths the edges of 3D views, which `addAntialiasing` offers to cameras under a name, whose uniforms and textures read and write as fields of the material by name, which tweens animate.
class AntialiasingMaterial3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an antialiasing material with `newAntialiasingMaterial(shader, [options])`, whose options are its `passes`, its `jitter`, a list of offsets, and the values of its uniforms and textures by name.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kOptionFields{"jitter", "passes"};

    // Sets a uniform or texture of the shader with `material:set(name, value)`, as a post material takes it, and reads it with `material:get(name)`.
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int getShader(lua_State* L);
};

} // namespace haylen::lua::graphics3d
