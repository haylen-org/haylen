#include "plugins/ContentPlugin.hpp"

#include <memory>

#include "content/UpdateScreen.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonValidator.hpp"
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

    // The plain data files of the content, which reload in place, so every holder of one reads the changed document.
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<const core::Json>>({
        .name = "json",
        .extensions = {".json"},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {}, "JSON asset options");
            return core::Json::object();
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return std::make_shared<core::Json>(core::Json::parse(request.bytes.begin(), request.bytes.end()));
        },
        .finalize = [](std::shared_ptr<void> decoded, const assets::Manager::Request&) { return decoded; },
        .reload = [](const std::shared_ptr<void>& asset, assets::Manager::Request& request) {
            *std::static_pointer_cast<core::Json>(asset) = core::Json::parse(request.bytes.begin(), request.bytes.end());
        },
    }, [](const std::shared_ptr<void>& asset) { return std::static_pointer_cast<const core::Json>(asset); }, getLifetime());
    // clang-format on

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
