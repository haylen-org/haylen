#include "viewport/ViewportPlugin.hpp"

#include <stdexcept>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaClient.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/viewport/ViewportClient.hpp"

namespace haylen::viewport {

void ViewportPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.viewport");
    definition.setName("Viewport");
    definition.provide(*this);
    definition.provide(mapping);
    definition.provide(ViewportClient::kName, service.getObject());
    definition.require(platform::SafeAreaClient::kName, safeAreaObject);
    definition.require(platform::TurnScreenClient::kName, turnScreenObject, core::PluginDefinition::Need::Optional);
    definition.hook<&ViewportPlugin::mapFrame>(core::Stages::kPlatform);
}

// The first mapping follows the design section of `haylen.json`, before any other plugin starts and reads it. The turn screen waits for the first frame, so an app that starts again in a window of the other shape shows it once it runs.
void ViewportPlugin::start(core::Engine& owner) {
    engine = &owner;
    const core::AppConfig& config = owner.getConfig();
    scaling = config.scaling;
    designSize = config.designSize;
    map(getFramebufferSize());

    const core::EventBus::Options first{.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}};
    core::EventBus& events = owner.getEvents();
    const core::TypeDescriptor* safeAreaChanged = owner.getTypes().find(platform::SafeAreaClient::SafeAreaChanged::kName);
    if (safeAreaChanged == nullptr) {
        throw std::logic_error("The event \"SafeAreaChanged\" of the safe area is not registered, so the viewport cannot follow the safe area.");
    }
    events.on(*safeAreaChanged, [this](core::EventBus::Event&) { remap(); }, first);
    events.on<core::Engine::WindowAttached>([this](const core::Engine::WindowAttached&, core::EventBus::Event&) { remap(); }, first);
    events.on<core::Engine::WindowDetached>([this](const core::Engine::WindowDetached&, core::EventBus::Event&) { remap(); }, first);
}

void ViewportPlugin::stop(core::Engine&) {
    showTurnScreen(false);
}

void ViewportPlugin::mapFrame(core::Engine&, const core::Plugin::StageContext&) {
    remap();
}

// Input positions live in design units, so they move with the viewport whenever it maps the screen differently, such as after a resize or a rotation. A window without area keeps the last mapping, which the app lays out for, until it has an area again.
void ViewportPlugin::remap() {
    const math::Vec2 framebuffer = getFramebufferSize();
    if (!(framebuffer.x >= 1.0F && framebuffer.y >= 1.0F)) {
        return;
    }

    const graphics::Viewport previous = mapping;
    const bool otherShape = map(framebuffer);
    const platform::TurnScreenClient turnScreen(turnScreenObject);
    showTurnScreen(otherShape && (!turnScreen.isPresent() || turnScreen.isWindowFillingScreen()));

    input::Input* input = engine->findService<input::Input>();
    if (input != nullptr && (mapping.getPixelRect() != previous.getPixelRect() || mapping.getVisibleRect() != previous.getVisibleRect())) {
        input->followViewport(previous, mapping);
    }

    if (mapping.getFramebufferSize() != previous.getFramebufferSize() || mapping.getDesignSize() != previous.getDesignSize() || mapping.getPixelRect() != previous.getPixelRect() || mapping.getSafeRect() != previous.getSafeRect()) {
        engine->requestRedraw();
    }

    const math::Rect2D safe = mapping.getSafeRect();
    if (safe != previous.getSafeRect()) {
        engine->getEvents().emit(core::Engine::WindowSafeAreaChanged{.x = safe.x, .y = safe.y, .width = safe.width, .height = safe.height});
    }
}

// A window of the other shape than the orientation of the app shows the whole design, which neither stretches nor leaves the window, and asks the person to turn the device while it fills the screen.
bool ViewportPlugin::map(math::Vec2 framebuffer) {
    const platform::EdgeInsets safeArea = platform::SafeAreaClient(safeAreaObject).getInsets();
    const math::Insets safeInsets{.left = safeArea.left, .top = safeArea.top, .right = safeArea.right, .bottom = safeArea.bottom};
    const bool otherShape = isWindowOfOtherShape(framebuffer);
    const bool fitting = scaling == ScalingPolicy::Fit || scaling == ScalingPolicy::PixelPerfect;
    const ScalingPolicy policy = otherShape && !fitting ? ScalingPolicy::Fit : scaling;
    mapping.update(framebuffer, getOrientedDesignSize(framebuffer), policy, safeInsets, engine->getWindow().getPixelDensity());
    return otherShape;
}

void ViewportPlugin::setScaling(ScalingPolicy value) {
    scaling = value;
    remap();
}

void ViewportPlugin::setDesignSize(math::Vec2 value) {
    designSize = value;
    remap();
}

// An app without a window lays its GUIs out at the size of its design, one pixel for each design unit, so they keep their layout for the window that comes.
math::Vec2 ViewportPlugin::getFramebufferSize() const noexcept {
    return engine->isWindowAttached() ? engine->getWindow().getFramebufferSize() : designSize;
}

// An app that turns with the device lays its design out along the screen, so a design taller than wide turns wide on a screen wider than tall, and the app keeps the size of its design units and lays out again as a native app does.
math::Vec2 ViewportPlugin::getOrientedDesignSize(math::Vec2 framebuffer) const noexcept {
    if (engine->getConfig().orientation != platform::Orientation::Any) {
        return designSize;
    }

    const bool turned = (framebuffer.x > framebuffer.y && designSize.x < designSize.y) || (framebuffer.x < framebuffer.y && designSize.x > designSize.y);
    return turned ? math::Vec2{designSize.y, designSize.x} : designSize;
}

// The system of a platform such as iPadOS turns and resizes the window whatever orientations the app takes, so the window of an app of one orientation may take the shape of the other one, while a square window fits both. A platform without `haylen.platform.TurnScreen` keeps the shape of every window.
bool ViewportPlugin::isWindowOfOtherShape(math::Vec2 framebuffer) const {
    const platform::Orientation orientation = engine->getConfig().orientation;
    const platform::TurnScreenClient turnScreen(turnScreenObject);
    if (orientation == platform::Orientation::Any || !turnScreen.isPresent() || !turnScreen.isWindowShapeFree()) {
        return false;
    }

    return orientation == platform::Orientation::Landscape ? framebuffer.y > framebuffer.x : framebuffer.x > framebuffer.y;
}

// The turn screen takes the background of the splash, as the launch screen and the turn screen of a web page do.
void ViewportPlugin::showTurnScreen(bool value) {
    if (value == turnScreenShown) {
        return;
    }

    turnScreenShown = value;
    const platform::TurnScreenClient turnScreen(turnScreenObject);
    if (!value) {
        turnScreen.hide();
        return;
    }

    const core::AppConfig::Splash& splash = engine->getConfig().splash;
    const platform::DeviceScreenClient::Orientation turned = engine->getConfig().orientation == platform::Orientation::Portrait ? platform::DeviceScreenClient::Orientation::Portrait : platform::DeviceScreenClient::Orientation::Landscape;
    turnScreen.show({.orientation = turned, .background = splash.background, .darkBackground = splash.darkBackground.value_or(splash.background)});
}

} // namespace haylen::viewport
