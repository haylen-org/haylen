#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/GltfTexturePrograms3D.hpp"
#include "3d/procedural/TexturePicture3D.hpp"
#include "3d/procedural/TextureProgram3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics3d {

// Paints the procedural graphs of `KHR_texture_procedurals` that the materials of a glTF document read into images. A graph that no image shows, such as one that reads the position of the surface, leaves the texture with the image that the file gives it, and a sentence says why.
class GltfProcedurals3D final {
  public:
    // How a painting is made: the texels of each side of one repeat of the texture coordinates, the longest side that the device samples and the jobs whose workers share its rows, or none for the calling thread alone.
    struct Options {
        int size = 0;
        int largestSide = 0;
        core::JobSystem* jobs = nullptr;
    };

    // An image of a graph with the place of its pixels among the texture coordinates of a set: the corner where it starts and its size, both in repeats. A side that repeats covers one repeat.
    struct Painting {
        graphics::Image image{};
        std::uint32_t coordinates = 0;
        math::Vec2 corner{};
        math::Vec2 size{1.0F, 1.0F};
        std::array<bool, 2> repeats{true, true};
    };

    GltfProcedurals3D(const gltf::GltfDocument3D& source, const graphics::ImageDecoders& imageDecoders, const Options& paintingOptions);

    // The painting of a texture of a material in the color space of its slot, which lives as long as this object, or null for a texture without a graph and for a graph that keeps its image.
    [[nodiscard]] const Painting* paint(const gltf::GltfMaterial3D::TextureInfo& info, std::size_t material, graphics::Texture::ColorSpace colorSpace);

    // One sentence for each graph that keeps the image of its textures or paints with fewer texels than the options ask for, each once.
    [[nodiscard]] std::vector<std::string> takeNotes() noexcept {
        return std::move(notes);
    }

  private:
    using Program = GltfTexturePrograms3D::Program;
    using Output = GltfTexturePrograms3D::Output;
    using Texel = Program::Texel;
    using Pictures = std::vector<const procedural3d::TexturePicture3D*>;

    // The texture coordinates that a material shows, from one corner to the other.
    struct Area {
        math::Vec2 corner{};
        math::Vec2 size{1.0F, 1.0F};

        friend bool operator==(const Area&, const Area&) = default;
    };

    struct Entry {
        Output output{};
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

    // The fewest rows of a painting that one job paints.
    static constexpr std::size_t kRowGrain = 4;

    // How many places of a painting tell whether it repeats, and the largest difference of a value that repeats.
    static constexpr std::size_t kProbes = 256;
    static constexpr float kProbeTolerance = 1.0F / 512.0F;

    [[nodiscard]] const Painting* findPainting(const Output& output, std::size_t material, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] Pictures readPictures(const Program& program);
    [[nodiscard]] Painting makePainting(std::size_t graph, const Program& program, const Area& area, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] std::array<int, 2> pickSides(const Program& program, const math::Vec2& size);
    void noteReduction(std::size_t graph, std::array<int, 2> sides, const math::Vec2& size);
    void addNote(std::string sentence);
    [[nodiscard]] const Area& measureArea(std::size_t material, std::uint32_t set);
    [[nodiscard]] static bool repeats(const Program& program, const Pictures& pictures, const Area& area, math::Vec2 step);
    [[nodiscard]] graphics::Image paintImage(const Program& program, const Pictures& pictures, const Painting& place, std::array<int, 2> sides, graphics::Texture::ColorSpace colorSpace) const;
    [[nodiscard]] static std::uint8_t encode(float value, bool isColor) noexcept;

    const gltf::GltfDocument3D& document;
    const graphics::ImageDecoders& decoders;
    Options options;
    GltfTexturePrograms3D programs;
    std::map<std::size_t, procedural3d::TexturePicture3D> decoded{};
    std::map<std::pair<std::size_t, std::uint32_t>, Area> areas{};
    std::vector<Entry> entries{};
    std::vector<std::string> notes{};
    std::uint64_t workLeft = kFileWork;
};

} // namespace haylen::graphics3d
