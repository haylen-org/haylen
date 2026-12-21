#include "platform/ReturnHoldPlugin.hpp"

#include <algorithm>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Style.hpp"
#include "platform/LaunchStack.hpp"

namespace haylen::platform {

void ReturnHoldPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform.return-hold");
    definition.setName("Return hold");
    definition.provide(*this);
    definition.hook<&ReturnHoldPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&ReturnHoldPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&ReturnHoldPlugin::renderOverlay>(core::Stages::kOverlay);
}

void ReturnHoldPlugin::start(core::Engine& engine) {
    hold.setGestures(chooseGestures(launches.getReturnHold(), engine.getConfig().input.returnHold));

    core::EventBus& events = engine.getEvents();
    listeners.add(events.on<core::Engine::WindowFocusLost>([this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { hold.cancel(); }));
    listeners.add(events.on<core::Engine::AppBackground>([this](const core::Engine::AppBackground&, core::EventBus::Event&) { hold.cancel(); }));

    // clang-format off
    listeners.add(engine.getService<input::Input>().listen([this, &engine](const platform::Event& event) {
        if (engine.isLaunched()) {
            hold.handleEvent(event, engine.getWindow().getDpiScale());
        }
    }, getLifetime()));
    // clang-format on
}

// The launched app decides each gesture that its `haylen.json` names, since its input may need it, and the launcher decides the others.
ReturnHoldGestures ReturnHoldPlugin::chooseGestures(const ReturnHoldGestures& launcher, const core::AppConfig::Input::ReturnHold& app) noexcept {
    return {
        .escape = app.escape.value_or(launcher.escape),
        .playPause = app.playPause.value_or(launcher.playPause),
        .gamepad = app.gamepad.value_or(launcher.gamepad),
        .fingers = app.fingers.value_or(launcher.fingers),
        .back = app.back.value_or(launcher.back),
    };
}

void ReturnHoldPlugin::stop(core::Engine&) {
    listeners.clear();
}

void ReturnHoldPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext& context) {
    if (engine.isLaunched() && hold.update(context.delta, engine.getService<input::Input>())) {
        engine.quit();
    }
}

void ReturnHoldPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool ReturnHoldPlugin::isMoving() const {
    return hold.isPending();
}

// A panel at the top of the safe area fills its bar as the hold goes on, in the points of the screen at any design size.
void ReturnHoldPlugin::renderOverlay(core::Engine& engine, const core::Plugin::StageContext&) {
    const float progress = hold.getProgress();
    if (progress <= 0.0F) {
        return;
    }

    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const float unit = engine.getWindow().getDpiScale() / viewport.getPixelsPerUnit().y;
    const math::Rect safe = viewport.getSafeRect();
    const float width = std::min(kWidth * unit, safe.width - 2.0F * kMargin * unit);
    const math::Rect panel{safe.x + (safe.width - width) * 0.5F, safe.y + kMargin * unit, width, kHeight * unit};
    const platform::ReturnOverlayStyle& style = launches.getReturnOverlay();

    canvas.begin({});
    canvas.drawPanel({.bounds = panel, .radius = 8.0F * unit, .color = style.panel, .borderWidth = unit, .borderColor = style.border});
    canvas.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Keep holding to return", {panel.x + panel.width * 0.5F, panel.y + 12.0F * unit}, {.size = kTextSize * unit, .color = style.text, .align = text::Alignment::Center, .anchor = {0.5F, 0.0F}});
    const math::Rect track{panel.x + 16.0F * unit, panel.getBottom() - 18.0F * unit, panel.width - 32.0F * unit, 6.0F * unit};
    const float round = track.height * 0.5F;
    canvas.drawPanel({.bounds = track, .radius = round, .color = style.track});
    canvas.drawPanel({.bounds = {track.x, track.y, std::max(track.height, track.width * progress), track.height}, .radius = round, .color = style.progress});
}

} // namespace haylen::platform
