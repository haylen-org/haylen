#include "plugins/ContentPlugin.hpp"

#include "content/UpdateScreen.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::plugins {

void ContentPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.content");
    definition.setName("Content");
    definition.provide(*this);
    definition.hook<&ContentPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&ContentPlugin::update>(core::Stages::kUpdate);
    definition.hook<&ContentPlugin::renderOverlay>(core::Stages::kOverlay);
}

ContentPlugin::ContentPlugin() = default;

ContentPlugin::~ContentPlugin() = default;

// The update screen takes the input of the player and the back button while it shows, so neither leaves the app nor reaches it.
void ContentPlugin::start(core::Engine& engine) {
    engine.getContent().start();

    // clang-format off
    engine.getService<input::Input>().listen([this](const platform::Event& event) {
        if (screen) {
            screen->handleEvent(event);
        }
    }, getLifetime());
    engine.getEvents().on<core::Engine::BackRequested>([this](const core::Engine::BackRequested&, core::EventBus::Event& event) {
        if (screen) {
            event.consume();
        }
    }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}});
    // clang-format on
}

void ContentPlugin::stop(core::Engine&) {
    screen.reset();
}

// The update screen shows while the app waits for required content that downloads, or after such a download failed, and never for the moment it takes to find the content on the device. The downloads advance every frame.
void ContentPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    content::ContentManager& manager = engine.getContent();
    manager.update();
    const bool waiting = manager.getProgress().totalBytes > 0 || manager.getStatus() == content::ContentManager::Status::Failed;
    if (!manager.isHoldingStart() || !waiting) {
        screen.reset();
        return;
    }

    if (!screen) {
        screen = std::make_unique<content::UpdateScreen>(engine);
    }

    screen->update();
}

void ContentPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool ContentPlugin::isMoving() const {
    return screen != nullptr;
}

void ContentPlugin::renderOverlay(core::Engine&, const core::Plugin::StageContext&) {
    if (screen) {
        screen->render();
    }
}

} // namespace haylen::plugins
