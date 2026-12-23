#include "haylen/3d/graphics/ModelExport3D.hpp"

#include <format>
#include <stdexcept>

#include "haylen/graphics/Image.hpp"

namespace haylen::graphics3d {

void ModelExport3D::check() const {
    if (!quality) {
        return;
    }

    if (images != Images::Jpeg) {
        throw std::invalid_argument(std::format("The option \"quality\" belongs to \"jpeg\" images, and \"{}\" images do not take it.", core::EnumNames<Images>::name(images)));
    }

    graphics::Image::checkJpegQuality(*quality);
}

} // namespace haylen::graphics3d
