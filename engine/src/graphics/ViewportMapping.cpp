#include "graphics/ViewportMapping.hpp"

#include <stdexcept>

#include "core/EngineState.hpp"
#include "platform/EnginePlatform.hpp"

namespace haylen::graphics {

ViewportMapping::ViewportMapping(core::Engine& owner, core::EngineState& engineState) : engine(owner), state(engineState) {
    const platform::Host& host = state.host;
    const math::Vec2 framebuffer = host.getFramebufferSize();
    state.viewport.update(framebuffer, getOrientedDesignSize(framebuffer), state.config.scaling, state.platform->getSafeAreaInsets(), host.getDpiScale());
}

// Input positions live in design units, so they move with the viewport whenever it maps the screen differently, such as after a resize or a rotation. A window without area keeps the last mapping, which the app lays out for, until it has an area again.
void ViewportMapping::remap() {
    if (!hasWindowArea()) {
        return;
    }

    platform::EnginePlatform& platform = *state.platform;
    Viewport& viewport = state.viewport;
    const Viewport previous = viewport;
    platform.refreshReservedInsets();
    const math::Vec2 framebuffer = getFramebufferSize();

    // A window of the other shape than the orientation of the app shows the whole design, which neither stretches nor leaves the window, and asks the person to turn the device while it fills the screen.
    const bool otherShape = isWindowOfOtherShape(framebuffer);
    const Viewport::ScalingPolicy configured = state.config.scaling;
    const bool fitting = configured == Viewport::ScalingPolicy::Fit || configured == Viewport::ScalingPolicy::PixelPerfect;
    const Viewport::ScalingPolicy scaling = otherShape && !fitting ? Viewport::ScalingPolicy::Fit : configured;
    viewport.update(framebuffer, getOrientedDesignSize(framebuffer), scaling, platform.getSafeAreaInsets(), state.host.getDpiScale());
    platform.showTurnScreen(otherShape && platform.isWindowFillingScreen());

    if (viewport.getPixelRect() != previous.getPixelRect() || viewport.getVisibleRect() != previous.getVisibleRect()) {
        state.input.followViewport(previous, viewport);
    }

    if (viewport.getFramebufferSize() != previous.getFramebufferSize() || viewport.getDesignSize() != previous.getDesignSize() || viewport.getPixelRect() != previous.getPixelRect() || viewport.getSafeRect() != previous.getSafeRect()) {
        engine.requestRedraw();
    }
}

void ViewportMapping::setScaling(Viewport::ScalingPolicy value) {
    state.config.scaling = value;
    remap();
}

void ViewportMapping::setDesignSize(math::Vec2 value) {
    if (!(value.x > 0.0F) || !(value.y > 0.0F)) {
        throw std::invalid_argument("The design size needs a positive width and height.");
    }

    state.config.designSize = value;
    remap();
}

// A window without area, such as a canvas that its page hides, has a framebuffer of no pixels, while an app without a window lays out at the size of its design.
bool ViewportMapping::hasWindowArea() const noexcept {
    const math::Vec2 framebuffer = getFramebufferSize();
    return framebuffer.x >= 1.0F && framebuffer.y >= 1.0F;
}

// An app without a window lays its GUIs out at the size of its design, one pixel for each design unit, so they keep their layout for the window that comes.
math::Vec2 ViewportMapping::getFramebufferSize() const noexcept {
    return state.platform->isWindowAttached() ? state.host.getFramebufferSize() : state.config.designSize;
}

// An app that turns with the device lays its design out along the screen, so a design taller than wide turns wide on a screen wider than tall, and the app keeps the size of its design units and lays out again as a native app does.
math::Vec2 ViewportMapping::getOrientedDesignSize(math::Vec2 framebuffer) const noexcept {
    const math::Vec2 design = state.config.designSize;
    if (state.config.orientation != platform::Orientation::Any) {
        return design;
    }

    const bool turned = (framebuffer.x > framebuffer.y && design.x < design.y) || (framebuffer.x < framebuffer.y && design.x > design.y);
    return turned ? math::Vec2{design.y, design.x} : design;
}

// The system of a platform such as iPadOS turns and resizes the window whatever orientations the app takes, so the window of an app of one orientation may take the shape of the other one, while a square window fits both.
bool ViewportMapping::isWindowOfOtherShape(math::Vec2 framebuffer) const {
    const platform::Orientation orientation = state.config.orientation;
    if (orientation == platform::Orientation::Any || !state.platform->isWindowShapeFree()) {
        return false;
    }

    return orientation == platform::Orientation::Landscape ? framebuffer.y > framebuffer.x : framebuffer.x > framebuffer.y;
}

} // namespace haylen::graphics
