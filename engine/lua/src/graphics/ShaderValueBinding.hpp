#pragma once

#include <lua.hpp>

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::lua::graphics {

// The Lua values of the uniforms and textures of a shader of an app, which a material of 3D and a post material of 3D take and return by name: a texture or `nil` for a texture of the shader, and a number, a `Vec2`, a `Vec3`, a `Mat4`, a color or a list of every number for a uniform.
class ShaderValueBinding final {
  public:
    // A value read from Lua: a texture, empty for `nil`, for a texture of the shader, or the numbers of a uniform, which stay valid until the next read, with whether they are the red, green, blue and alpha of a color.
    struct Value {
        bool texture = false;
        haylen::graphics::Texture image{};
        std::span<const float> numbers{};
        bool color = false;
    };

    // Reads the value at the index for the uniform or the texture of the name. A color fills a `vec3` with its red, green and blue and any other uniform with all four. Throws `std::invalid_argument` for a name that the shader lacks.
    [[nodiscard]] static Value read(lua_State* L, int index, const haylen::graphics::Shader& shader, std::string_view name);

    // Reads the numbers at the index without a shader: a number, a `Vec2`, a `Vec3`, a `Mat4`, a color, with all four of its numbers, or a list of numbers.
    [[nodiscard]] static Value readNumbers(lua_State* L, int index);

    // Pushes a texture or `nil` for a texture of the shader, and for a uniform a number, `Vec2`, `Vec3` or `Color` for a single `float`, `int`, `vec2`, `vec3` or `vec4` and a list of its numbers for the others.
    static void push(lua_State* L, const haylen::graphics::Shader& shader, std::string_view name, const haylen::graphics::Texture& image, std::span<const float> numbers);

    // Reads the values of the table at the index by the names of the uniforms and textures of the shader into `values`, besides the keys of `skipped`, which the table holds for something else.
    static void readValues(lua_State* L, int index, const haylen::graphics::Shader& shader, haylen::graphics::ShaderValues& values, std::span<const std::string_view> skipped);

    // Pushes the value that `values` hold for the uniform or the texture of the name.
    static void push(lua_State* L, const haylen::graphics::Shader& shader, const haylen::graphics::ShaderValues& values, std::string_view name);

  private:
    [[nodiscard]] static const haylen::graphics::Shader::Uniform& findUniform(const haylen::graphics::Shader& shader, std::string_view name);

    // The numbers of the last value read, kept from call to call.
    inline static std::array<float, 16> fixed{};
    inline static std::vector<float> scratch;
};

} // namespace haylen::lua::graphics
