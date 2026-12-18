#include "plugins/ViewportService.hpp"

#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "plugins/ViewportPlugin.hpp"

namespace haylen::plugins {

viewport::ViewportClient::Mapping ViewportService::getMapping() noexcept {
    const graphics::Viewport& mapping = plugin.getMapping();
    return {.framebufferSize = mapping.getFramebufferSize(), .designSize = mapping.getDesignSize(), .scaling = mapping.getScaling(), .pixelRect = mapping.getPixelRect(), .visibleRect = mapping.getVisibleRect(), .safeRect = mapping.getSafeRect(), .next = nullptr};
}

void ViewportService::setScaling(viewport::ScalingPolicy scaling) noexcept {
    plugin.setScaling(scaling);
}

void ViewportService::setDesignSize(math::Vec2 size) {
    if (!(size.x > 0.0F) || !(size.y > 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The design size needs a positive width and height.");
    }

    plugin.setDesignSize(size);
}

math::Vec2 ViewportService::toDesign(math::Vec2 point) noexcept {
    return plugin.getMapping().toDesign(point);
}

math::Vec2 ViewportService::toFramebuffer(math::Vec2 point) noexcept {
    return plugin.getMapping().toFramebuffer(point);
}

} // namespace haylen::plugins
