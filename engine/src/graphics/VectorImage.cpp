#include "haylen/graphics/VectorImage.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "graphics/VectorImageResource.hpp"
#include "haylen/graphics/VectorPicture.hpp"

namespace haylen::graphics {

VectorImage::VectorImage(std::unique_ptr<const VectorPicture> picture) : resource(std::make_shared<VectorImageResource>(std::move(picture))) {}

math::Vec2 VectorImage::getSize() const {
    return resource->getSize();
}

std::uint32_t VectorImage::getId() const {
    return resource->getId();
}

std::pair<int, int> VectorImage::getRasterSize(math::Vec2 size, float scale) noexcept {
    return {std::max(1, static_cast<int>(std::ceil(size.x * scale))), std::max(1, static_cast<int>(std::ceil(size.y * scale)))};
}

// The size is checked in floating point before it becomes whole pixels, so an image of any size fails with the reason instead of overflowing.
Image VectorImage::rasterize(float scale) const {
    const math::Vec2 extent = resource->getSize() * scale;
    if (!(std::ceil(extent.x) <= static_cast<float>(Image::kMaxSide) && std::ceil(extent.y) <= static_cast<float>(Image::kMaxSide))) {
        throw std::invalid_argument("The raster of the vector image at this scale would have more than " + std::to_string(Image::kMaxSide) + " pixels on a side. Rasterize it at a smaller scale.");
    }

    Image image = resource->getPicture().rasterize(scale);
    const auto [width, height] = getRasterSize(resource->getSize(), scale);
    if (image.getWidth() != width || image.getHeight() != height) {
        throw std::runtime_error("A vector image did not rasterize into the " + std::to_string(width) + " by " + std::to_string(height) + " pixels of its size. Report it to the author of the reader of its format.");
    }

    return image;
}

std::vector<VectorImage::Area> VectorImage::getAreas(float tolerance) const {
    if (!(std::isfinite(tolerance) && tolerance >= 0.0F)) {
        throw std::invalid_argument("The tolerance of the areas of a vector image must be a finite number of 0 or more.");
    }

    const math::Vec2 size = resource->getSize();
    return resource->getPicture().getAreas(tolerance > 0.0F ? tolerance : std::max(size.x, size.y) * 0.001F);
}

} // namespace haylen::graphics
