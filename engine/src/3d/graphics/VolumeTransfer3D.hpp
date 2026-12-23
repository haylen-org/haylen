#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The table of the transfer function of a volume, which `volume3d.glsl` reads: the colors in linear light times their alpha with the alpha, at even places across the window of values, and the integral of them from the start of the window up to each place, so the mean between two values is exact whatever lies between them.
class VolumeTransfer3D final {
  public:
    static constexpr std::size_t kColumns = 256;
    static constexpr std::size_t kRows = 2;

    VolumeTransfer3D() = default;

    // Between two points, the color and the alpha change evenly, and past the first and the last one they hold.
    void build(std::span<const Volume3D::TransferPoint> points);

    // The color times its alpha at a place in the window, from 0 to 1, whose ends hold past it.
    [[nodiscard]] math::Vec4 look(float place) const noexcept;

    // The mean of the transfer function from one place to another one, whichever is first, as `volume_mean` of the shader works it out.
    [[nodiscard]] math::Vec4 average(float from, float to) const noexcept;

    // Whether a value between two places of the window shows.
    [[nodiscard]] bool isShowing(math::FloatRange places) const noexcept;

    [[nodiscard]] std::span<const math::Vec4> getTexels() const noexcept {
        return texels;
    }

  private:
    static constexpr float kLastColumn = static_cast<float>(kColumns - 1);

    // The integral of the transfer function from the start of the window to a place, which goes on past the window.
    [[nodiscard]] math::Vec4 integrate(float place) const noexcept;

    // The color and the alpha of the points at a place, the alpha apart from the color.
    [[nodiscard]] static math::Vec4 blend(std::span<const Volume3D::TransferPoint> points, float place) noexcept;

    std::array<math::Vec4, kColumns * kRows> texels{};

    // How many columns before each one have an alpha.
    std::array<std::size_t, kColumns + 1> shown{};
};

} // namespace haylen::graphics3d
