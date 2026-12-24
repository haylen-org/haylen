#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "haylen/core/Result.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// How `Graphics3DPlugin::encodeSvg` draws a view of a world of 3D into an SVG image, whose faces and lines stay sharp at every size, such as for a diagram or a printed page.
struct SvgExport3D {
    // Receives the text of the image, or the reason it could not be drawn.
    using Callback = std::function<void(core::Result<std::string> image)>;

    // The most faces that an image holds, with the parts of the faces that others cut.
    static constexpr std::size_t kMaxFaces = 250'000;

    // The size of the image in its own units, which are pixels at its natural size, each from 1 to `graphics::Image::kMaxSide`.
    int width = 0;
    int height = 0;

    // The color behind the world, sRGB, or none for an image that shows what lies under it.
    std::optional<math::Color> background{};

    // How much a face darkens as it turns away from the light, which stands behind the camera, above it and to its left, from 0 for flat colors to 1 for black.
    float shading = 0.6F;

    // The width of the lines of the image in its units, 0 for no lines, their color, sRGB with its alpha, and the angle in radians between two faces from which their edge has a line. An outline and the border of an open surface have one at every angle.
    float edgeWidth = 1.0F;
    math::Color edgeColor = math::Color::black();
    float edgeAngle = math::Math::kPi / 6.0F;

    // Throws `std::invalid_argument` for a value out of its range.
    void check() const;

    // Throws `std::invalid_argument` for more faces than an image holds.
    static void checkFaces(std::size_t count);
};

} // namespace haylen::graphics3d
