#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::test {

// Compares the images that GPU devices draw with the pixels a test expects and with the reference files in `engine/tests/data/gpu`, which hold for every graphics API and which `GpuTestFiles` finds, in subfolders such as `3d/`. An image compares with a PNG file of its name. The light of an HDR target, as `graphics::Device::readTargetLight` reads it, compares with a Portable FloatMap of its name, a `.pfm` file: the text `PF`, a line break, the width and the height in pixels apart by a space, a line break, a negative scale such as `-1.0`, which says that the floats are little endian, a line break, then three floats of 32 bits for each pixel, red, green and blue, row after row from the bottom row to the top. A run with the environment variable `HAYLEN_GPU_REFERENCES` set to `write` writes the references instead of comparing with them, and a run that fails keeps what it drew and the difference in the output folder of `GpuTestFiles`.
class ImageComparison final {
  public:
    // How many pixels differ in a channel by more than the tolerance, and the largest difference of any channel.
    struct Result {
        int differing = 0;
        int largest = 0;
    };

    // The difference in 255ths that a channel of an image may take, and the pixels that may pass it.
    struct Tolerance {
        int channel = 0;
        int allowedPixels = 0;
    };

    // How many pixels of light differ in a color by more than the relative tolerance, the largest relative difference and how many pixels hold a channel that is infinite or not a number.
    struct LightResult {
        int differing = 0;
        float largest = 0.0F;
        int notFinite = 0;
    };

    // The difference that a color of light may take as a share of the reference, such as 0.02 for two percent, and the pixels that may pass it.
    struct LightTolerance {
        float relative = 0.0F;
        int allowedPixels = 0;
    };

    // The tolerance of the outputs that hold whole numbers, such as flat colors without light, masks and cuts, whose every pixel matches on every graphics API.
    static constexpr Tolerance kExact{.channel = 0, .allowedPixels = 0};

    // A reference color below this light compares as this light, so the relative tolerance of a black pixel is not zero.
    static constexpr float kDarkestLight = 1.0F / 255.0F;

    // Two images of the same size, compared channel by channel.
    [[nodiscard]] static Result compare(const graphics::Image& actual, const graphics::Image& expected, int tolerance);

    // Fails the running test when the image differs from the reference of the name by more than the tolerance in more than the allowed pixels, or when no reference exists.
    static void expectReference(const graphics::Image& actual, std::string_view name, Tolerance tolerance);

    // Two lights of the same size, compared color by color against the expected light, where a pixel of the actual light that is infinite or not a number always differs.
    [[nodiscard]] static LightResult compareLight(const graphics::Device::TargetLight& actual, const graphics::Device::TargetLight& expected, float relative);

    // Fails the running test when the light holds a channel that is infinite or not a number, when it differs from the reference of the name by more than the tolerance in more than the allowed pixels, or when no reference exists or it is damaged.
    static void expectLightReference(const graphics::Device::TargetLight& actual, std::string_view name, LightTolerance tolerance);

    // The light of a Portable FloatMap, with alpha one, or nothing when the bytes are not one of finite colors.
    [[nodiscard]] static std::optional<graphics::Device::TargetLight> decodeLight(std::span<const std::uint8_t> bytes);

    // The Portable FloatMap of the colors of the light, whose alpha it leaves out.
    [[nodiscard]] static std::vector<std::uint8_t> encodeLight(const graphics::Device::TargetLight& light);

  private:
    static constexpr int kMaxLightSide = 16384;

    [[nodiscard]] static bool isWritingReferences();
    [[nodiscard]] static bool isFinite(const graphics::Device::TargetLight& light, std::size_t pixel);
    [[nodiscard]] static int countNotFinite(const graphics::Device::TargetLight& light);
    [[nodiscard]] static float getRelativeDifference(float drawn, float wanted);
    [[nodiscard]] static graphics::Image makeDifference(const graphics::Image& actual, const graphics::Image& expected);
    [[nodiscard]] static graphics::Image makeLightImage(const graphics::Device::TargetLight& light);
    [[nodiscard]] static graphics::Image makeLightDifference(const graphics::Device::TargetLight& actual, const graphics::Device::TargetLight& expected);
    [[nodiscard]] static std::optional<int> readNumber(std::string_view text);
    [[nodiscard]] static std::uint32_t readWord(const std::uint8_t* bytes);
    static void writeWord(std::vector<std::uint8_t>& bytes, std::uint32_t word);
    static void write(const graphics::Image& image, const std::filesystem::path& path);
    static void write(std::span<const std::uint8_t> bytes, const std::filesystem::path& path);
};

} // namespace haylen::test
