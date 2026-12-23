#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/EffectMaterial3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::EffectMaterial3D> {
    static constexpr const char* kName = "haylen.EffectMaterial3D";
    using Storage = std::shared_ptr<haylen::graphics3d::EffectMaterial3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `EffectMaterial3D` class of `haylen.graphics3d`, a shader of the app that measures the light of the screen on the surfaces of 3D views, which `addEffect` offers to cameras under a name, whose uniforms and textures read and write as fields of the material by name, which tweens animate.
class EffectMaterial3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an effect material with `newEffectMaterial(shader, [options])`, whose options are its `output`, its `passes`, its `denoise`, a table with the options of its denoiser, and the values of its uniforms and textures by name.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kOptionFields{"denoise", "output", "passes"};
    static constexpr std::array<std::string_view, 3> kDenoiseFields{"followsRoughness", "history", "spatialPasses"};

    [[nodiscard]] static std::optional<haylen::graphics3d::Denoiser3D::Options> readDenoise(lua_State* L, int index);

    // Sets a uniform or texture of the shader with `material:set(name, value)`, as a post material takes it, and reads it with `material:get(name)`.
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int getShader(lua_State* L);
};

} // namespace haylen::lua::graphics3d
