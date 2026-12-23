#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Numbers that many materials share, kept by the name of a collection and the name of a uniform, which the uniform blocks of their shaders read. A block named `scene_` with the name of a collection reads the parameters of the renderer, such as the wind of `scene_wind` or the points of `scene_steps` that push the grass away, and a block named `view_` with that name reads the parameters of the camera of the view, such as the point of `view_reveal` that walls open around. One change of a collection reaches every surface that reads it from the next frame, for the cost of writing its block, whatever the count of the materials.
class Parameters3D final {
  public:
    // The numbers of a uniform, all of an array or a matrix in column order, or the red, green, blue and alpha of a color, whose first three fill a `vec3`.
    struct Value {
        std::string name;
        std::vector<float> numbers;
        bool color = false;

        friend bool operator==(const Value&, const Value&) = default;
    };

    // The values of a collection, in the order they were first set.
    struct Collection {
        std::string name;
        std::vector<Value> values;

        friend bool operator==(const Collection&, const Collection&) = default;
    };

    // The collection that a uniform block reads, of the camera of the view or of the renderer.
    struct Place {
        bool ofView = false;
        std::string_view collection;
    };

    static constexpr std::string_view kScenePrefix = "scene_";
    static constexpr std::string_view kViewPrefix = "view_";

    // Sets a uniform of a collection, which starts with its first uniform, while the others keep their values. A color fills a `vec3` with its red, green and blue and a `vec4` with all four. Throws `std::invalid_argument` for a name of a collection or a uniform that no block can hold, since it takes letters, digits and underscores alone, for no numbers and for a number that is not finite.
    void set(std::string_view collection, std::string_view uniform, std::span<const float> numbers);
    void set(std::string_view collection, std::string_view uniform, math::Color color);

    // Takes a collection away, so the blocks that read it hold zeros, and returns whether it was there.
    bool remove(std::string_view collection) noexcept;

    // Every collection, in the order they were first set.
    [[nodiscard]] const std::vector<Collection>& getCollections() const noexcept {
        return collections;
    }

    // Returns the collection of the name, or nullptr.
    [[nodiscard]] const Collection* find(std::string_view collection) const noexcept;

    // Returns the collection that a block of a shader reads, or nothing for a block that the material fills.
    [[nodiscard]] static std::optional<Place> findPlace(const graphics::Shader::Block& block) noexcept;

    // Throws `std::invalid_argument` for a uniform of the shader that a collection fills, which a material therefore does not set.
    static void checkMaterialUniform(const graphics::Shader& shader, std::string_view uniform);

    // Throws as `checkMaterialUniform` does for the values of a material that hold such a uniform.
    static void checkMaterialValues(const graphics::Shader& shader, const graphics::ShaderValues& values);

    // Writes the block of the shader at the index, which reads a collection, into `bytes`, which hold its size: the numbers of the collection, or zeros while the collection was never set. Throws `std::invalid_argument` for a collection that lacks a uniform of the block or gives it another count of numbers than its type takes.
    void pack(const graphics::Shader& shader, std::size_t block, std::span<std::byte> bytes) const;

    // Folds the numbers of the collections of the renderer that the shader reads into a digest, which changes with them.
    [[nodiscard]] std::uint64_t digestScene(const graphics::Shader& shader, std::uint64_t digest) const;

    friend bool operator==(const Parameters3D&, const Parameters3D&) = default;

  private:
    void store(std::string_view collection, std::string_view uniform, std::span<const float> numbers, bool color);
    static void checkName(std::string_view name, std::string_view role);

    std::vector<Collection> collections;
};

} // namespace haylen::graphics3d
