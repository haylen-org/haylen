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

// Numbers that many materials share, kept by the name of a collection and the name of a uniform, which the uniform blocks of their shaders read. A block named `scene_` with the name of a collection reads the parameters of the renderer, such as the wind of `scene_wind` or the points of `scene_steps` that push the grass away, and a block named `view_` with that name reads the parameters of the camera of the view, such as the point of `view_reveal` that walls open around. One change of a collection reaches every surface that reads it from the next frame, for the cost of writing its block, whatever the count of the materials. A uniform of a `scene_` block whose name ends in `_before` reads what the frame before drew of the uniform without that ending, so a surface that moves its vertices by a parameter tells how far they moved.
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
    static constexpr std::string_view kBeforeSuffix = "_before";

    // Sets a uniform of a collection, which starts with its first uniform, while the others keep their values. A color fills a `vec3` with its red, green and blue and a `vec4` with all four. Throws `std::invalid_argument` for a name of a collection or a uniform that no block can hold, since it takes letters, digits and underscores alone, for no numbers and for a number that is not finite.
    void set(std::string_view collection, std::string_view uniform, std::span<const float> numbers);
    void set(std::string_view collection, std::string_view uniform, math::Color color);

    // Takes a collection away, so the blocks that read it hold zeros, and returns whether it was there.
    bool remove(std::string_view collection) noexcept;

    // Keeps the values that a frame drew, which the uniforms that end in `_before` read until the next call.
    void keepDrawn();

    // Lets go of the values that the last frame drew, so the uniforms that end in `_before` read those of now, as in a frame in which the origin of the world moved and the places that the last frame drew no longer lie where they say.
    void forgetDrawn() noexcept;

    // Every collection, in the order they were first set.
    [[nodiscard]] const std::vector<Collection>& getCollections() const noexcept {
        return collections;
    }

    // Returns the collection of the name, or nullptr.
    [[nodiscard]] const Collection* find(std::string_view collection) const noexcept;

    // Returns the collection that a block of a shader reads, or nothing for a block that the material fills.
    [[nodiscard]] static std::optional<Place> findPlace(const graphics::Shader::Block& block) noexcept;

    // Throws `std::invalid_argument` for a parameter of the scene whose name ends in `_before`, which the renderer fills.
    static void checkSceneName(std::string_view uniform);

    // Throws `std::invalid_argument` for a uniform of the shader that a collection fills, which a material therefore does not set.
    static void checkMaterialUniform(const graphics::Shader& shader, std::string_view uniform);

    // Throws as `checkMaterialUniform` does for the values of a material that hold such a uniform.
    static void checkMaterialValues(const graphics::Shader& shader, const graphics::ShaderValues& values);

    // Writes the block of the shader at the index, which reads a collection, into `bytes`, which hold its size: the numbers of the collection, or zeros while the collection was never set. A uniform that ends in `_before` takes the numbers of the collection until a frame drew the parameter with as many numbers. Throws `std::invalid_argument` for a collection that lacks a uniform of the block or gives it another count of numbers than its type takes.
    void pack(const graphics::Shader& shader, std::size_t block, std::span<std::byte> bytes) const;

    // Folds the numbers of the collections of the renderer that the shader reads into a digest, which changes with them, and once more in the frame after a change for a shader that reads those of the frame before.
    [[nodiscard]] std::uint64_t digestScene(const graphics::Shader& shader, std::uint64_t digest) const;

    friend bool operator==(const Parameters3D&, const Parameters3D&) = default;

  private:
    void store(std::string_view collection, std::string_view uniform, std::span<const float> numbers, bool color);
    static void checkName(std::string_view name, std::string_view role);
    [[nodiscard]] static const Collection* findCollection(const std::vector<Collection>& collections, std::string_view name) noexcept;
    [[nodiscard]] static const Value* findValue(const Collection& collection, std::string_view uniform) noexcept;

    // The parameter that a uniform of the scene which ends in `_before` belongs to, or nothing for any other uniform.
    [[nodiscard]] static std::optional<std::string_view> findBase(const Place& place, std::string_view uniform) noexcept;

    // The value that the last frame drew of the parameter, or the value of now for one that no frame drew with as many numbers.
    [[nodiscard]] const Value& getDrawn(std::string_view collection, const Value& now) const noexcept;

    std::vector<Collection> collections;
    std::vector<Collection> drawnCollections;
};

} // namespace haylen::graphics3d
