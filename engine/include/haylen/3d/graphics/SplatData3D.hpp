#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The gaussian splats of a cloud on the CPU, which `Splats3D::create` sends to the GPU: the center of each splat in meters, the rotation and the scale of its ellipsoid, whose scale is the standard deviation of the gaussian along each of its axes in meters, its opacity from 0 to 1, and the coefficients of the spherical harmonics of its color, `(degree + 1)²` for each splat one after another, the coefficient of degree 0 first, in the order of `KHR_gaussian_splatting`. The color of a splat in a direction is the sum of its harmonics in that direction plus one half, below 0 clamped to 0, in its color space: display sRGB, as most captures keep their colors, or linear sRGB.
struct SplatData3D {
    enum class ColorSpace : std::uint8_t {
        Srgb,
        Linear,
    };

    // The axes that the splats of a file lie in: `RightUpBack` with `x` to the right, `y` up and `z` toward the viewer, which a camera of Haylen without a turn sees upright from the front, and `LeftUpFront` with `x` to the left and `z` away from the viewer, as glTF looks at a model, half a turn around `y` from the first.
    enum class Axes : std::uint8_t {
        RightUpBack,
        LeftUpFront,
    };

    // The highest degree of the spherical harmonics of a cloud and the most splats of one cloud.
    static constexpr int kMaxDegree = 4;
    static constexpr std::size_t kMaxSplats = std::size_t{1} << 24U;

    // How many standard deviations an ellipse of a splat reaches, past which its gaussian draws nothing.
    static constexpr float kCutoff = 3.0F;

    std::vector<math::Vec3> positions{};
    std::vector<math::Quat> rotations{};
    std::vector<math::Vec3> scales{};
    std::vector<float> opacities{};
    int degree = 0;
    std::vector<math::Vec3> harmonics{};
    ColorSpace colorSpace = ColorSpace::Srgb;

    [[nodiscard]] std::size_t size() const noexcept {
        return positions.size();
    }

    // Reads the splats of a file of the compressed format SPZ, of version 1 to 4, on any thread, in display sRGB. The files store their splats in the axes `RightUpBack`, and `axes` names the axes that the cloud takes. Throws `std::runtime_error` with a sentence that names the file for bytes that are damaged or in another version and for more splats than `kMaxSplats`.
    [[nodiscard]] static SplatData3D fromSpz(std::span<const std::uint8_t> bytes, std::string_view file, Axes axes = Axes::RightUpBack);

    // The coefficients of the spherical harmonics of one splat at a degree.
    [[nodiscard]] static std::size_t getCoefficientCount(int degree) noexcept {
        const auto side = static_cast<std::size_t>(degree + 1);
        return side * side;
    }

    // The box around every splat out to `kCutoff` standard deviations along its longest axis.
    [[nodiscard]] math::Box3D computeBounds() const noexcept;

    // Throws `std::invalid_argument` for an empty cloud, more splats than `kMaxSplats`, rotations, scales or opacities of another count than the positions, a degree outside 0 to `kMaxDegree`, another count of coefficients than the degree asks for, a value that is not finite, a rotation of length 0, a scale below 0 or an opacity outside 0 to 1.
    void validate() const;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::SplatData3D::ColorSpace> : EnumTable<haylen::graphics3d::SplatData3D::ColorSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"srgb", Value::Srgb}, {"linear", Value::Linear}}};
};

template <> struct EnumNames<haylen::graphics3d::SplatData3D::Axes> : EnumTable<haylen::graphics3d::SplatData3D::Axes> {
    static constexpr std::array<Entry, 2> kNames{{{"rightUpBack", Value::RightUpBack}, {"leftUpFront", Value::LeftUpFront}}};
};

} // namespace haylen::core
