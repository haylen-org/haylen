#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "graphics/HdrImage.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::tools::model {

// The mip levels of a texture that the model tool encodes, from the largest, as four floats for each pixel: the linear light of an image of high dynamic range, the linear light of an image of sRGB, or the values of an image of linear values such as a normal map, so every smaller level averages what the eye sees or what the shader reads. The colors of an image of sRGB and of light weigh by their alpha as they average, so the color of a transparent pixel never reaches the edge of a shape.
class TextureLevels final {
  public:
    // One level and its size in pixels.
    struct Level {
        int width = 0;
        int height = 0;
        std::vector<float> values;
    };

    // The values of an image of 8 bits for each channel, whose colors decode from sRGB into linear light when `srgb` is set.
    [[nodiscard]] static TextureLevels fromImage(const graphics::Image& image, bool srgb);

    // The light of an image of high dynamic range.
    [[nodiscard]] static TextureLevels fromLight(graphics::HdrImage image);

    // Halves the image until its longest side holds at most `maxSize` pixels, then adds every smaller level down to one pixel when `mipmaps` is set. The vectors of a normal map keep a length of 1 in every level.
    void shrink(int maxSize, bool mipmaps, bool normalMap);

    [[nodiscard]] bool isHdr() const noexcept {
        return hdr;
    }
    [[nodiscard]] bool isSrgb() const noexcept {
        return srgb;
    }
    [[nodiscard]] std::span<const Level> getLevels() const noexcept {
        return levels;
    }

    // The bytes of a level, four for each pixel, its light encoded again in sRGB for a texture of sRGB.
    [[nodiscard]] std::vector<std::uint8_t> toBytes(std::size_t level) const;

    // The half floats of a level, four for each pixel, with light past the largest half float kept at it and light below `lowest` kept at `lowest`.
    [[nodiscard]] std::vector<std::uint16_t> toHalves(std::size_t level, float lowest) const;

  private:
    TextureLevels(Level largest, bool highDynamicRange, bool sRgb) : levels{std::move(largest)}, hdr(highDynamicRange), srgb(sRgb) {}

    [[nodiscard]] Level halve(const Level& level, bool normalMap) const;
    static void weighColors(const Level& level, Level& smaller);
    static void normalize(std::span<float> values) noexcept;

    std::vector<Level> levels;
    bool hdr = false;
    bool srgb = false;
};

} // namespace haylen::tools::model
