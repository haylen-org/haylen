#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "3d/procedural/TextureGraph3D.hpp"
#include "3d/procedural/TextureGraphParser3D.hpp"
#include "3d/procedural/TexturePicture3D.hpp"
#include "3d/procedural/TextureProgram3D.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Material.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// Paints the procedural graphs of `KHR_texture_procedurals` that the materials of a glTF document read into images. A graph that no image shows, such as one that reads the position of the surface, leaves the texture with the image that the file gives it, and a sentence says why.
class GltfProcedurals3D final {
  public:
    // How a painting is made: the texels of each side of one repeat of the texture coordinates, and the longest side that the device samples.
    struct Options {
        int size = 0;
        int largestSide = 0;
    };

    // An image of a graph with the place of its pixels among the texture coordinates of a set: the corner where it starts and its size, both in repeats. A side that repeats covers one repeat.
    struct Painting {
        graphics::Image image{};
        std::uint32_t coordinates = 0;
        math::Vec2 corner{};
        math::Vec2 size{1.0F, 1.0F};
        std::array<bool, 2> repeats{true, true};
    };

    GltfProcedurals3D(const gltf::Document& source, const graphics::ImageDecoders& imageDecoders, const Options& paintingOptions);

    // The painting of a texture of a material in the color space of its slot, which lives as long as this object, or null for a texture without a graph and for a graph that keeps its image.
    [[nodiscard]] const Painting* paint(const gltf::Material::TextureInfo& info, std::size_t material, graphics::Texture::ColorSpace colorSpace);

    // One sentence for each graph that keeps the image of its textures or paints with fewer texels than the options ask for, each once.
    [[nodiscard]] std::vector<std::string> takeNotes() noexcept {
        return std::move(notes);
    }

  private:
    using Program = procedural3d::TextureProgram3D;
    using Texel = Program::Texel;
    using Pictures = std::vector<const procedural3d::TexturePicture3D*>;

    // The texture coordinates that a material shows, from one corner to the other.
    struct Area {
        math::Vec2 corner{};
        math::Vec2 size{1.0F, 1.0F};

        friend bool operator==(const Area&, const Area&) = default;
    };

    struct Entry {
        std::size_t graph = 0;
        std::string output{};
        graphics::Texture::ColorSpace colorSpace = graphics::Texture::ColorSpace::Linear;
        Area area{};
        std::unique_ptr<const Painting> painting{};
    };

    // The longest side of a painting.
    static constexpr int kLargestSide = 2048;
    static constexpr int kSmallestSide = 16;

    // The most work that one painting and all those of a file may take, where one unit is the sum of two numbers, and the least that a texel counts, which bounds the memory of the paintings. A graph past it paints with fewer texels.
    static constexpr std::uint64_t kPaintingWork = std::uint64_t{1} << 31U;
    static constexpr std::uint64_t kFileWork = std::uint64_t{1} << 33U;
    static constexpr std::uint64_t kLeastWork = 256;

    // How many places of a painting tell whether it repeats, and the largest difference of a value that repeats.
    static constexpr std::size_t kProbes = 256;
    static constexpr float kProbeTolerance = 1.0F / 512.0F;

    [[nodiscard]] const Painting* findPainting(std::size_t graph, const std::string& output, std::size_t material, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] const Program& compile(std::size_t graph, const std::string& output);
    [[nodiscard]] const procedural3d::TextureGraph3D& readGraph(std::size_t graph);
    [[nodiscard]] Pictures readPictures(const Program& program);
    [[nodiscard]] Painting makePainting(std::size_t graph, const Program& program, const Area& area, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] std::array<int, 2> pickSides(const Program& program, const math::Vec2& size);
    void noteReduction(std::size_t graph, std::array<int, 2> sides, const math::Vec2& size);
    void addNote(std::string sentence);

    // The place of a graph and its name, or the place alone for a graph without one.
    [[nodiscard]] std::string describe(std::size_t graph) const;
    [[nodiscard]] const Area& measureArea(std::size_t material, std::uint32_t set);
    [[nodiscard]] static bool repeats(const Program& program, const Pictures& pictures, const Area& area, math::Vec2 step);
    [[nodiscard]] static graphics::Image paintImage(const Program& program, const Pictures& pictures, const Painting& place, std::array<int, 2> sides, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] static std::uint8_t encode(float value, bool isColor) noexcept;

    const gltf::Document& document;
    const graphics::ImageDecoders& decoders;
    Options options;
    core::Json extension;
    std::optional<std::vector<procedural3d::TextureGraphParser3D::Definition>> definitions{};
    std::map<std::size_t, procedural3d::TextureGraph3D> graphs{};
    std::map<std::pair<std::size_t, std::string>, Program> programs{};
    std::map<std::size_t, procedural3d::TexturePicture3D> decoded{};
    std::map<std::pair<std::size_t, std::uint32_t>, Area> areas{};
    std::vector<Entry> entries{};
    std::vector<std::string> notes{};
    std::uint64_t workLeft = kFileWork;
};

} // namespace haylen::graphics3d
