#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/HdrImage.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Vec3.hpp"

struct exr_channel;
struct exr_context;
struct exr_image;
struct exr_part;

namespace haylen::tools::model {

// Reads the linear light of an OpenEXR image of an app, which the texture encoder turns into a KTX2 texture, since no device of an app reads OpenEXR. The image is the first part of the file, its channels `R`, `G`, `B` and `A`, its luminance `Y` alone as gray, or its luminance and chroma, with an alpha of 1 where it has no `A`, and the light moves from the primaries and the white point that the file declares to those of sRGB, with its colors divided by the alpha that OpenEXR multiplies them by.
class ExrConverter final {
  public:
    // Tells whether the data starts with the signature of an OpenEXR file.
    [[nodiscard]] static bool isExr(std::span<const std::uint8_t> encoded) noexcept;

    // The light of the image of the data, red, green, blue and alpha for each pixel, with the primaries of sRGB, of at most the side that the caller names, whose four floats of each pixel also bound the memory of the channels that the reader loads. The name of the file only names it in the errors.
    [[nodiscard]] static graphics::HdrImage decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file = {});

  private:
    // Frees what the reader of OpenEXR made with the allocator of C.
    struct Release {
        void operator()(void* memory) const noexcept;
    };

    // Destroys a context of the reader of OpenEXR, which holds its limits of memory.
    struct ContextRelease {
        void operator()(exr_context* context) const noexcept;
    };

    // Frees an image that the reader of OpenEXR loaded, with everything it holds.
    struct ImageRelease {
        void operator()(exr_image* image) const noexcept;
    };

    // The chromaticities of OpenEXR: the x and y of red, green, blue and the white point.
    using Chromaticities = std::array<float, 8>;

    // The four bytes that start every OpenEXR file.
    static constexpr std::array<std::uint8_t, 4> kSignature{0x76, 0x2F, 0x31, 0x01};

    // The primaries and the white point of sRGB, which an OpenEXR file takes when it declares none.
    static constexpr Chromaticities kSrgb{0.64F, 0.33F, 0.30F, 0.60F, 0.15F, 0.06F, 0.3127F, 0.3290F};

    // The largest light that the conversion takes, far past any light that exists, whose colors stay finite once they are divided by the smallest alpha of a half float and averaged.
    static constexpr float kLargestLight = 1.0e24F;

    // Throws for a result of the reader of OpenEXR that is no success, with a sentence for what went wrong.
    static void check(int result, const std::string& subject);

    [[nodiscard]] static std::vector<float> readLight(const exr_part& part, const std::string& subject);
    static void toStraight(std::span<float, 4> pixel) noexcept;
    [[nodiscard]] static std::optional<std::size_t> findChannel(std::span<const exr_channel> channels, std::string_view name);
    [[nodiscard]] static math::Mat3 getToSrgb(const Chromaticities& chromaticities, const std::string& subject);
    [[nodiscard]] static math::Mat3 getToXyz(const Chromaticities& chromaticities);
    [[nodiscard]] static math::Vec3 toXyz(float x, float y);
    [[nodiscard]] static std::size_t getTextureBytes(int width, int height) noexcept;
    [[nodiscard]] static std::string describe(std::string_view file);
};

} // namespace haylen::tools::model
