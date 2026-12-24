#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

// The values that a draw gives the uniforms and textures of a shader of an app or a plugin, kept by name, as a material of 2D, a material of 3D and a post material of 3D keep them. A value stays by its name when the shader takes new contents, so a reloaded shader takes the values that still fit its uniforms. Every method that names a uniform or a texture checks it against the shader it takes.
class ShaderValues final {
  public:
    ShaderValues() = default;
    ShaderValues(const ShaderValues& other) = default;
    ShaderValues(ShaderValues&& other) noexcept = default;

    // Values of the same names keep their storage, so what keeps the values of the last draw takes those that move in every frame without allocating.
    ShaderValues& operator=(const ShaderValues& other);
    ShaderValues& operator=(ShaderValues&& other) noexcept = default;
    ~ShaderValues() = default;

    // Sets a uniform by name: the numbers of the whole uniform at once, an array or a matrix in column order, and returns whether its numbers changed. Throws `std::invalid_argument` when the shader has no such uniform, the count does not fit its type or a number is not finite.
    bool set(const Shader& shader, std::string_view name, std::span<const float> values);

    // Sets a uniform of a `vec3` with the red, green and blue of a color, or of a `vec4` with all four, and returns whether its numbers changed.
    bool set(const Shader& shader, std::string_view name, math::Color value);

    // Sets a texture by name, or takes it away with an empty texture, and returns whether the texture of the name changed. Throws `std::invalid_argument` when the shader has no such texture, the texture is of another kind than the shader declares, a depth texture goes where the shader samples colors or the other way around, a texture of a format that the device samples only without filtering goes where the shader filters, or a texture that filters goes where the shader reads without filtering.
    bool setTexture(const Shader& shader, std::string_view name, Texture texture);

    // The numbers of a uniform as the shader reads them, those of an integer uniform rounded to the nearest one, those that the shader gives it or zeros until a value that fits it is set. Throws as `set` does for a name that the shader lacks.
    [[nodiscard]] std::vector<float> get(const Shader& shader, std::string_view name) const;

    // Whether a value of the name is set, whatever the shader.
    [[nodiscard]] bool has(std::string_view name) const noexcept;

    // The texture set by a name, or an empty texture. Throws as `setTexture` does for a name that the shader lacks.
    [[nodiscard]] Texture getTexture(const Shader& shader, std::string_view name) const;

    // The texture set for a texture slot of the shader, or an empty texture.
    [[nodiscard]] Texture getTextureAt(const Shader& shader, int slot) const;

    // The numbers that a uniform takes: those of its type, for each element of an array.
    [[nodiscard]] static std::size_t getCount(const Shader::Uniform& uniform) noexcept;

    // Writes the numbers of a uniform, `getCount` of them, into the bytes of its block.
    static void write(const Shader::Uniform& uniform, std::span<const float> numbers, std::span<std::byte> block);

    // Throws `std::invalid_argument` for a value or a texture whose name the shader lacks or whose numbers do not fit its uniform, such as values set for another shader.
    void check(const Shader& shader) const;

    // The bytes of every uniform block of the shader one after another, each at its size.
    [[nodiscard]] static std::size_t getPackedSize(const Shader& shader);

    // Writes the blocks of the shader into `bytes`, `getPackedSize` of them, with the values that fit their uniforms and what the shader gives the others.
    void pack(const Shader& shader, std::span<std::byte> bytes) const;

    [[nodiscard]] bool empty() const noexcept {
        return values.empty() && textures.empty();
    }

    [[nodiscard]] bool operator==(const ShaderValues& other) const = default;

  private:
    template <typename Value> static void assign(std::map<std::string, Value, std::less<>>& target, const std::map<std::string, Value, std::less<>>& source);

    // The numbers that a uniform takes from the values or from the shader, or nothing for zeros.
    [[nodiscard]] const std::vector<float>* findNumbers(const Shader& shader, const Shader::Uniform& uniform) const;

    [[nodiscard]] static const Shader::Uniform& findUniform(const Shader& shader, std::string_view name);
    [[nodiscard]] static const Shader::TextureSlot& findTexture(const Shader& shader, std::string_view name);
    [[nodiscard]] static bool isInteger(Shader::UniformType type) noexcept;

    std::map<std::string, std::vector<float>, std::less<>> values;
    std::map<std::string, Texture, std::less<>> textures;
};

} // namespace haylen::graphics
