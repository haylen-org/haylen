#include "haylen/2d/graphics/PixelCanvas2D.hpp"

#include <format>
#include <stdexcept>

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics2d {

PixelCanvas2D::PixelCanvas2D(graphics::Device& device, int width, int height, Options value) : size{static_cast<float>(width), static_cast<float>(height)}, options(value) {
    if (width < 1 || height < 1) {
        throw std::invalid_argument("A pixel canvas needs a width and a height of one pixel or more.");
    }

    // The image keeps a border of one pixel on each side, which the largest texture of the device holds too.
    const int largest = device.getMaxTextureSize() - 2;
    if (width > largest || height > largest) {
        throw std::invalid_argument(std::format("A pixel canvas has at most {} pixels on a side on this device, and {} by {} pixels is larger.", largest, width, height));
    }

    target = device.createRenderTarget(width + 2, height + 2, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
}

// The camera renders at the whole pixel nearest to where it is, and the part of a pixel it moved is what the draw shifts the image by. A camera anchored at the top-left corner steps back one pixel along the axes of its view, so the border of the image lies around the view on that side too.
void PixelCanvas2D::begin(Renderer2D& renderer, const Camera2D& camera, const Renderer2D::CanvasOptions& canvasOptions) {
    Camera2D snapped = camera;
    snapped.viewport.reset();
    snapped.pixelSnap = true;
    const math::Vec2 zoom = camera.getZoom();
    const float rotation = camera.getRenderRotation();
    const math::Vec2 exact = camera.getRenderPosition() * zoom;
    const math::Vec2 between = exact - math::Vec2::round(exact);
    snapped.position -= between / zoom;

    if (snapped.anchor == Camera2D::Anchor::TopLeft) {
        snapped.position -= (math::Vec2{1.0F, 1.0F} / zoom).rotated(rotation);
    }

    renderer.beginTarget(target, snapped, canvasOptions);
    fraction = options.smooth && rotation == 0.0F ? between : math::Vec2{};
}

void PixelCanvas2D::draw(Renderer2D& renderer, const math::Rect2D& area, const DrawOrder2D& order) const {
    renderer.draw({.texture = target.getTexture(), .source = {1.0F + fraction.x, 1.0F + fraction.y, size.x, size.y}, .position = area.getMin(), .size = area.getSize(), .pivot = {0.0F, 0.0F}, .order = order});
}

} // namespace haylen::graphics2d
