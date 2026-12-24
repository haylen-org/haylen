#include "viewport/ViewportService.hpp"

#include <cmath>

#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "viewport/ViewportPlugin.hpp"

namespace haylen::viewport {

ViewportClient::Mapping ViewportService::getMapping() noexcept {
    const graphics::Viewport& mapping = plugin.getMapping();
    return {.framebufferSize = mapping.getFramebufferSize(), .designSize = mapping.getDesignSize(), .scaling = mapping.getScaling(), .pixelRect = mapping.getPixelRect(), .visibleRect = mapping.getVisibleRect(), .safeRect = mapping.getSafeRect(), .next = nullptr};
}

void ViewportService::setScaling(ScalingPolicy scaling) {
    plugin.setScaling(scaling);
}

void ViewportService::setDesignSize(math::Vec2 size) {
    const bool valid = std::isfinite(size.x) && std::isfinite(size.y) && size.x > 0.0F && size.y > 0.0F;
    if (!valid) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The design size needs a finite and positive width and height.");
    }

    plugin.setDesignSize(size);
}

math::Vec2 ViewportService::toDesign(math::Vec2 point) noexcept {
    return plugin.getMapping().toDesign(point);
}

math::Vec2 ViewportService::toFramebuffer(math::Vec2 point) noexcept {
    return plugin.getMapping().toFramebuffer(point);
}

} // namespace haylen::viewport
