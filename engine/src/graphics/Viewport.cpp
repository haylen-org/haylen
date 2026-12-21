#include "haylen/graphics/Viewport.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics {

math::Rect2D Viewport::centered(math::Vec2 container, math::Vec2 size) noexcept {
    return {(container.x - size.x) * 0.5F, (container.y - size.y) * 0.5F, size.x, size.y};
}

// Every axis spans the framebuffer at the scale, except an axis the scale comes from, which spans the design size exactly. Dividing by the scale there could miss the design size by a rounding error, which would center the area at a tiny negative offset.
math::Vec2 Viewport::getVisibleSize(math::Vec2 ratio, float scale) const noexcept {
    const math::Vec2 spanned = framebufferSize / scale;
    return {ratio.x == scale ? designSize.x : spanned.x, ratio.y == scale ? designSize.y : spanned.y};
}

void Viewport::update(math::Vec2 framebuffer, math::Vec2 design, viewport::ScalingPolicy scaling, const math::Insets& safeInsetsPixels, float pixelsPerPoint) noexcept {
    framebufferSize = {std::max(1.0F, framebuffer.x), std::max(1.0F, framebuffer.y)};
    designSize = {std::max(1.0F, design.x), std::max(1.0F, design.y)};
    policy = scaling;

    const math::Vec2 ratio = framebufferSize / designSize;
    const math::Rect2D designRect{0.0F, 0.0F, designSize.x, designSize.y};
    const math::Rect2D fullFramebuffer{0.0F, 0.0F, framebufferSize.x, framebufferSize.y};

    switch (policy) {
    case viewport::ScalingPolicy::Fit: {
        const float scale = std::min(ratio.x, ratio.y);
        pixelRect = centered(framebufferSize, designSize * scale);
        visibleRect = designRect;
        break;
    }
    case viewport::ScalingPolicy::PixelPerfect: {
        // A framebuffer smaller than the design area shrinks it by a whole divisor, so the whole design stays visible at an integer ratio of pixels.
        const float fit = std::min(ratio.x, ratio.y);
        const math::Vec2 scaled = fit >= 1.0F ? designSize * std::floor(fit) : designSize / std::ceil(std::max(designSize.x / framebufferSize.x, designSize.y / framebufferSize.y));
        pixelRect = centered(framebufferSize, scaled);
        visibleRect = designRect;
        break;
    }
    case viewport::ScalingPolicy::Fill: {
        const float scale = std::max(ratio.x, ratio.y);
        pixelRect = fullFramebuffer;
        visibleRect = centered(designSize, getVisibleSize(ratio, scale));
        break;
    }
    case viewport::ScalingPolicy::Stretch:
        pixelRect = fullFramebuffer;
        visibleRect = designRect;
        break;
    case viewport::ScalingPolicy::Expand: {
        const float scale = std::min(ratio.x, ratio.y);
        pixelRect = fullFramebuffer;
        visibleRect = centered(designSize, getVisibleSize(ratio, scale));
        break;
    }
    case viewport::ScalingPolicy::FitWidth:
        pixelRect = fullFramebuffer;
        visibleRect = centered(designSize, getVisibleSize(ratio, ratio.x));
        break;
    case viewport::ScalingPolicy::None:
        pixelRect = fullFramebuffer;
        visibleRect = {0.0F, 0.0F, framebufferSize.x / std::max(pixelsPerPoint, 0.01F), framebufferSize.y / std::max(pixelsPerPoint, 0.01F)};
        break;
    }

    // The edges land on whole pixels, as the GPU places the viewport, so a centered area never starts half a pixel in and input maps to what the screen shows. The area keeps at least one pixel, so a design far longer than the framebuffer still maps to it.
    const math::Vec2 low = math::Vec2::min(math::Vec2::round(pixelRect.getMin()), framebufferSize - math::Vec2{1.0F, 1.0F});
    pixelRect = math::Rect2D::fromMinMax(low, math::Vec2::max(math::Vec2::round(pixelRect.getMax()), low + math::Vec2{1.0F, 1.0F}));

    const math::Rect2D safePixels = fullFramebuffer.inset(safeInsetsPixels).intersection(pixelRect);
    safeRect = math::Rect2D::fromMinMax(toDesign(safePixels.getMin()), toDesign(safePixels.getMax()));
}

math::Vec2 Viewport::getPixelsPerUnit() const noexcept {
    return pixelRect.getSize() / visibleRect.getSize();
}

math::Vec2 Viewport::toDesign(math::Vec2 framebufferPoint) const noexcept {
    return visibleRect.getMin() + (framebufferPoint - pixelRect.getMin()) / getPixelsPerUnit();
}

math::Vec2 Viewport::toFramebuffer(math::Vec2 designPoint) const noexcept {
    return pixelRect.getMin() + (designPoint - visibleRect.getMin()) * getPixelsPerUnit();
}

} // namespace haylen::graphics
