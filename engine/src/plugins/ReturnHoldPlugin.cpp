#include "plugins/ReturnHoldPlugin.hpp"

#include <algorithm>
#include <cstddef>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Style.hpp"
#include "platform/Host.hpp"

namespace haylen::plugins {

void ReturnHoldPlugin::start(core::Engine& engine) {
    core::EventBus& events = engine.getEvents();
    listeners.add(events.on<core::Engine::WindowFocusLost>([this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { hold.cancel(); }));
    listeners.add(events.on<core::Engine::AppBackground>([this](const core::Engine::AppBackground&, core::EventBus::Event&) { hold.cancel(); }));
}

void ReturnHoldPlugin::stop(core::Engine&) {
    listeners.clear();
}

void ReturnHoldPlugin::event(core::Engine& engine, const platform::Event& event) {
    if (engine.isLaunched()) {
        hold.handleEvent(event, engine.getWindow().getDpiScale());
    }
}

// The back button of a gamepad counts too, such as the one of a controller paired with a TV.
void ReturnHoldPlugin::beginFrame(core::Engine& engine, float deltaSeconds) {
    if (!engine.isLaunched()) {
        return;
    }

    const input::Input& input = engine.getInput();
    bool backHeld = host.isBackHeld();
    for (std::size_t index = 0; index < input::Input::kMaxGamepads && !backHeld; ++index) {
        const input::GamepadState& gamepad = input.getGamepad(index);
        backHeld = gamepad.connected && gamepad.buttons[static_cast<std::size_t>(input::GamepadButton::Back)];
    }

    if (hold.update(deltaSeconds, backHeld)) {
        engine.quit();
    }
}

bool ReturnHoldPlugin::isAnimating() const {
    return hold.isPending();
}

// A panel at the top of the safe area fills its bar as the hold goes on, in the points of the screen at any design size.
void ReturnHoldPlugin::renderOverlay(core::Engine& engine) {
    const float progress = hold.getProgress();
    if (progress <= 0.0F) {
        return;
    }

    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    const graphics::Viewport& viewport = engine.getViewport();
    const float unit = engine.getWindow().getDpiScale() / viewport.getPixelsPerUnit().y;
    const math::Rect safe = viewport.getSafeRect();
    const float width = std::min(kWidth * unit, safe.width - 2.0F * kMargin * unit);
    const math::Rect panel{safe.x + (safe.width - width) * 0.5F, safe.y + kMargin * unit, width, kHeight * unit};
    const platform::ReturnOverlayStyle& style = host.getReturnOverlayStyle();

    canvas.begin({});
    canvas.drawPanel({.bounds = panel, .radius = 8.0F * unit, .color = style.panel, .borderWidth = unit, .borderColor = style.border});
    canvas.drawText(*engine.getDefaultFont(), "Keep holding to return", {panel.x + panel.width * 0.5F, panel.y + 12.0F * unit}, {.size = kTextSize * unit, .color = style.text, .align = text::Alignment::Center, .anchor = {0.5F, 0.0F}});
    const math::Rect track{panel.x + 16.0F * unit, panel.getBottom() - 18.0F * unit, panel.width - 32.0F * unit, 6.0F * unit};
    const float round = track.height * 0.5F;
    canvas.drawPanel({.bounds = track, .radius = round, .color = style.track});
    canvas.drawPanel({.bounds = {track.x, track.y, std::max(track.height, track.width * progress), track.height}, .radius = round, .color = style.progress});
}

} // namespace haylen::plugins
