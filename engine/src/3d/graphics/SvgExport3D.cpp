#include "haylen/3d/graphics/SvgExport3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/graphics/Image.hpp"
#include "math/AngleLimit.hpp"

namespace haylen::graphics3d {

void SvgExport3D::check() const {
    if (width < 1 || height < 1 || width > graphics::Image::kMaxSide || height > graphics::Image::kMaxSide) {
        throw std::invalid_argument(std::format("An SVG image of a 3D view takes a \"width\" and a \"height\" from 1 to {}.", graphics::Image::kMaxSide));
    }

    if (!(shading >= 0.0F && shading <= 1.0F)) {
        throw std::invalid_argument("The option \"shading\" of an SVG image of a 3D view must be a number from 0 to 1.");
    }

    if (!(edgeWidth >= 0.0F && std::isfinite(edgeWidth))) {
        throw std::invalid_argument("The option \"edgeWidth\" of an SVG image of a 3D view must be a finite number that is not negative.");
    }

    if (!math::AngleLimit::halfTurn().holds(edgeAngle)) {
        throw std::invalid_argument("The option \"edgeAngle\" of an SVG image of a 3D view must be an angle from 0 to pi radians.");
    }

    for (const math::Color& color : {background.value_or(math::Color::black()), edgeColor}) {
        if (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b) || !std::isfinite(color.a)) {
            throw std::invalid_argument("The colors of an SVG image of a 3D view must hold finite numbers.");
        }
    }
}

void SvgExport3D::checkFaces(std::size_t count) {
    if (count > kMaxFaces) {
        throw std::invalid_argument(std::format("The view shows more than {} faces, the most that an SVG image of a 3D view holds, counting the parts of faces that pass through each other. Hide meshes from the layers of the camera, or give them fewer triangles.", kMaxFaces));
    }
}

} // namespace haylen::graphics3d
