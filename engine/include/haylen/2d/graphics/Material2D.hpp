#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

struct MaterialResource2D;

// Shared handle to a custom shader with values for its uniforms and textures. Draws take a material through their draw order, which replaces how their pixels are shaded for sprites, batches, batches with several textures or sprite data, primitives, meshes and text in every canvas, and post-processing chains of world canvases run materials over the whole image. A draw keeps the values its material had when it was made.
class Material2D final {
  public:
    // The variants a material shader holds of its one program, by their features: one for each kind of draw, `batch`, `text`, `mesh` and `shape` beside the sprite without one, and each also with `lit` for lit canvases, which the shader library `haylen/material.glsl` declares for every source that includes it.
    static const std::array<std::array<std::string_view, 2>, 10> kVariants;

    // The features of a variant, without the empty names of `kVariants`.
    [[nodiscard]] static std::span<const std::string_view> getFeatures(std::size_t variant) noexcept;

    Material2D() = default;

    // Throws `std::invalid_argument` when the shader is empty, holds more than one program of its source or lacks one of the variants.
    explicit Material2D(graphics::Shader shader);

    [[nodiscard]] bool isValid() const noexcept {
        return resource != nullptr;
    }
    [[nodiscard]] const graphics::Shader& getShader() const;

    // Sets a uniform by name: a number fills a `float` or `int`, a vector fills a `vec2`, a color fills a `vec3` with its red, green and blue or a `vec4` with all four, and a transform fills a `mat4`. Throws `std::invalid_argument` when the shader has no such uniform, the value does not fit its type or a number is not finite or, in a uniform of integers, out of the range of 32 bits. A value equal to the one that the material has changes nothing, so draws around it still merge.
    void set(std::string_view name, float value);
    void set(std::string_view name, math::Vec2 value);
    void set(std::string_view name, math::Color value);
    void set(std::string_view name, const math::Transform2D& value);

    // Sets every number of a uniform at once, such as the 16 numbers of a `mat4` in column order or all the elements of an array, and throws `std::invalid_argument` when the count does not match.
    void set(std::string_view name, std::span<const float> values);
    void setTexture(std::string_view name, graphics::Texture texture);

    // Returns the numbers of a uniform, which are zero until it is set.
    [[nodiscard]] std::vector<float> get(std::string_view name) const;
    [[nodiscard]] graphics::Texture getTexture(std::string_view name) const;

    [[nodiscard]] const std::shared_ptr<MaterialResource2D>& getResource() const noexcept {
        return resource;
    }
    [[nodiscard]] bool operator==(const Material2D& other) const noexcept {
        return resource == other.resource;
    }

  private:
    [[nodiscard]] MaterialResource2D& getChecked() const;

    std::shared_ptr<MaterialResource2D> resource;
};

} // namespace haylen::graphics2d
