#pragma once

#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MaterialGraph3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::tools::model {

// Builds the material graph of a material of glTF from the functions of `ProceduralFunctions`, with the values that its nodes make and the textures that the material gives it.
class ShaderGraphBuilder final {
  public:
    using Texel = std::array<float, 4>;
    using Link = graphics3d::MaterialGraph3D::Link;

    // A value of 1 to 4 numbers that every pixel shares or that a node makes. One number serves an input of any count.
    struct Value {
        std::size_t lanes = 1;
        std::optional<Texel> constant{};
        Link link{};

        // Whether the value changes smoothly from pixel to pixel, as the mipmap of an image that reads its coordinates needs.
        bool isSmooth = true;
    };

    // A texture that the material sets under the name of its parameter: the texture of the slot of a glTF material and whether it holds colors.
    struct Texture {
        std::string name{};
        core::Json info{};
        bool isColor = false;
    };

    // The most textures that a material graph reads.
    static constexpr std::size_t kMaxTextures = 5;

    [[nodiscard]] static Value constant(float number) noexcept {
        return {.constant = Texel{number, number, number, number}};
    }
    [[nodiscard]] static Value constant(const Texel& numbers, std::size_t lanes) noexcept {
        return {.lanes = lanes, .constant = numbers};
    }

    // The first texture coordinates of the mesh, and the color of its vertices, which is white for a mesh without one.
    [[nodiscard]] Value readCoordinates();
    [[nodiscard]] Value readVertexColor();

    // Calls a function of `ProceduralFunctions` by its name. Throws `std::invalid_argument` for an input that gives fewer numbers than the function takes, with a sentence that continues the name of its node.
    [[nodiscard]] Value call(std::string_view function, std::span<const Value> inputs, std::size_t lanes, int octaves = 0);
    [[nodiscard]] Value call(std::string_view function, std::initializer_list<Value> inputs, std::size_t lanes, int octaves = 0);

    // Some numbers of a value from a place on, and the numbers of several values one after the other.
    [[nodiscard]] static Value pick(const Value& value, std::size_t first, std::size_t count);
    [[nodiscard]] Value join(std::span<const Value> parts);
    [[nodiscard]] Value join(std::initializer_list<Value> parts);

    // Gives the material a texture and returns the name of its parameter, or returns nothing when the material already reads as many as it may.
    [[nodiscard]] std::optional<std::string> addTexture(const core::Json& info, bool isColor);

    // The texel of a texture at coordinates, its colors in linear light, and the coordinates of the texture of a slot, which its transform places.
    [[nodiscard]] Value readTexture(const std::string& name, const Value& coordinates);
    [[nodiscard]] Value placeTexture(const std::string& name);

    // The normal in the world of a normal texture, whose slope the strength scales.
    [[nodiscard]] Value readNormal(const std::string& name, float strength);

    [[nodiscard]] static graphics3d::MaterialGraph3D::Input writeInput(const Value& value, std::size_t lanes);
    [[nodiscard]] graphics3d::MaterialGraph3D& getGraph() noexcept {
        return graph;
    }
    [[nodiscard]] const std::vector<Texture>& getTextures() const noexcept {
        return textures;
    }

  private:
    [[nodiscard]] static Value readParameter(const std::string& name, std::string_view end);

    graphics3d::MaterialGraph3D graph{};
    std::vector<Texture> textures{};
    std::set<std::string> functions{};
};

} // namespace haylen::tools::model
