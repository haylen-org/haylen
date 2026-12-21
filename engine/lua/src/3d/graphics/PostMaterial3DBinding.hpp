#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::PostMaterial3D> {
    static constexpr const char* kName = "haylen.PostMaterial3D";
    using Storage = std::shared_ptr<haylen::graphics3d::PostMaterial3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `PostMaterial3D` class of `haylen.graphics3d`, a shader of the app that runs at a stage of the post chain in one pass or in several, which `addPostEffect` offers to cameras under a name, whose uniforms and textures read and write as fields of the material by name, which tweens animate, and whose settings in `camera.post` are the values of its uniforms and textures by name.
class PostMaterial3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a post material with `newPostMaterial(shader, [options])`, whose options are its `stage`, its `passes` and the values of its uniforms and textures by name.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kOptionFields{"stage", "passes"};
    static constexpr std::array<std::string_view, 2> kPassFields{"features", "scale"};

    // Reads the values of the uniforms and textures of the shader by name from the table at the index into `values`, skipping the keys `skipped`.
    static void readValues(lua_State* L, int index, const haylen::graphics::Shader& shader, haylen::graphics::ShaderValues& values, std::span<const std::string_view> skipped);

    // Reads the list of the option `passes` of the table at the index, each a table of the `features` of its variant and its `scale`.
    [[nodiscard]] static std::vector<haylen::graphics3d::PostMaterial3D::Pass> readPasses(lua_State* L, int index);

    // Reads the values that a camera gives the material from the table at the index, which start from the values of the material, and pushes them as a table of every uniform and every texture that they set.
    [[nodiscard]] static haylen::graphics3d::PostMaterial3D::Settings readSettings(lua_State* L, int index, const haylen::graphics3d::PostMaterial3D& material);
    static void pushSettings(lua_State* L, const haylen::graphics3d::PostMaterial3D::Settings& settings);
    static void pushValue(lua_State* L, const haylen::graphics::Shader& shader, const haylen::graphics::ShaderValues& values, std::string_view name);

    // Sets a uniform or texture of the shader with `material:set(name, value)`, as a material of 3D takes it, and reads it with `material:get(name)`.
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int getShader(lua_State* L);
    static int getStage(lua_State* L);
};

} // namespace haylen::lua::graphics3d
