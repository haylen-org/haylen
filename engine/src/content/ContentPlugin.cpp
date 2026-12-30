#include "content/ContentPlugin.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content/UpdateScreen.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/content/DownloadsClient.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/content/UpdateScreensClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/StartScreenClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::content {

void ContentPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.content");
    definition.setName("Content");
    definition.provide(*this);
    definition.require(TransportClient::kName, transportObject);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(input::Input::kService, inputObject);
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.require(text::FontLibrary::kService, fontsObject);
    definition.require(platform::StartScreenClient::kName, startScreenObject, core::PluginDefinition::Need::Optional);
    definition.provide(DownloadsClient::kName, downloads.getObject());
    definition.provide(UpdateScreensClient::kName, screens.getObject());
    definition.hook<&ContentPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&ContentPlugin::update>(core::Stages::kUpdate);
    definition.hook<&ContentPlugin::renderOverlay>(core::Stages::kOverlay);
}

ContentPlugin::ContentPlugin() = default;

ContentPlugin::~ContentPlugin() = default;

// The update screen takes the input of the player and the back button while it shows, so neither leaves the app nor reaches it.
void ContentPlugin::start(core::Engine& engine) {
    transport.emplace(TransportClient(transportObject), engine.getJobs());
    engine.getContent().start(*transport);
    downloads.start(engine.getContent(), core::Owners(engine.getKernel()));
    screens.start(engine, core::LifetimesClient(lifetimesObject));
    engine.getAssets().addSource(std::make_shared<AssetSource>(engine.getContent()), getLifetime());

    // The plain data files of the content, which reload in place, so every holder of one reads the changed document.
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<const core::Json>, core::Json, core::Json>({
        .name = "json",
        .extensions = {".json"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return core::Json::parse(request.bytes.begin(), request.bytes.end()); },
        .finalize = [](core::Json document, const assets::Manager::Request&) { return std::make_shared<core::Json>(std::move(document)); },
        .view = [](std::shared_ptr<core::Json> document) { return std::shared_ptr<const core::Json>(std::move(document)); },
        .reload = [](const std::shared_ptr<core::Json>& document, assets::Manager::Request& request) {
            *document = core::Json::parse(request.bytes.begin(), request.bytes.end());
        },
    }, getLifetime());
    // clang-format on

    // clang-format off
    engine.getService<input::Input>().on([this](const platform::Event& event) {
        if (screen && !screens.isShowing()) {
            screen->handleEvent(event);
        }
    }, getLifetime());
    engine.getEvents().on<core::Engine::BackRequested>([this](const core::Engine::BackRequested&, core::EventBus::Event& event) {
        if (screen) {
            event.consume();
        }
    }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}});
    engine.getEvents().on<core::Engine::AppStarted>([this](const core::Engine::AppStarted&, core::EventBus::Event&) {
        appStarted = true;
    }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = true, .owner = getLifetime(), .filter = {}});
    // clang-format on
}

void ContentPlugin::stop(core::Engine& engine) {
    screens.stop();
    downloads.stop();
    engine.getContent().stop();
    transport.reset();
    screen.reset();
}

// The update screen shows while the app waits for required content that downloads and no screen of the platform shows the progress, or after such a download failed, and never for the moment it takes to find the content on the device. The downloads advance every frame.
void ContentPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    ContentManager& manager = engine.getContent();
    transport->update();
    manager.update();
    const bool waiting = manager.isHoldingStart() && (manager.getProgress().totalBytes > 0 || manager.getStatus() == ContentManager::Status::Failed);
    covered = waiting && showOnStartScreen(manager);
    if (!waiting || covered) {
        screens.hide();
        screen.reset();
        return;
    }

    if (!screen) {
        screen = std::make_unique<UpdateScreen>(engine);
        screens.show();
    }

    if (screens.isShowing()) {
        const std::string status = screen->getStatus();
        screens.update(describe(engine, status));
    } else {
        screen->update();
    }
}

UpdateScreenClient::Progress ContentPlugin::describe(core::Engine& engine, const std::string& status) {
    const ContentManager& manager = engine.getContent();
    const ContentManager::Progress& progress = manager.getProgress();
    return {.receivedBytes = progress.receivedBytes, .totalBytes = progress.totalBytes, .failed = manager.getStatus() == ContentManager::Status::Failed, .canQuit = engine.getWindow().canQuit(), .status = status};
}

void ContentPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool ContentPlugin::AssetSource::isLocal(std::string_view path) const {
    return manager.isLocal(path);
}

void ContentPlugin::AssetSource::acquire(std::vector<std::string> paths, Progress progress, Completion done) {
    // clang-format off
    manager.acquire(paths, [progress = std::move(progress)](const ContentManager::Progress& brought) {
        if (progress) {
            progress(brought.totalBytes == 0 ? 1.0F : static_cast<float>(brought.receivedBytes) / static_cast<float>(brought.totalBytes));
        }
    }, [done = std::move(done)](const core::Result<void, Error>& brought) {
        done(brought.isOk() ? core::Result<void>() : core::Result<void>(brought.getFailure().getFailure()));
    });
    // clang-format on
}

bool ContentPlugin::isMoving() const {
    return screen != nullptr || covered;
}

// A failure shows on the update screen, which gives its reason and tries again.
bool ContentPlugin::showOnStartScreen(const ContentManager& manager) const {
    const platform::StartScreenClient startScreen(startScreenObject);
    if (!startScreen.isPresent() || screens.hasScreens() || manager.getStatus() == ContentManager::Status::Failed) {
        return false;
    }

    const ContentManager::Progress& progress = manager.getProgress();
    return startScreen.showProgress(progress.receivedBytes, progress.totalBytes);
}

// Until the app starts, a frame without an update screen holds nothing for a person to see, so the screen of the platform stays over it.
void ContentPlugin::renderOverlay(core::Engine& engine, const core::Plugin::StageContext&) {
    if (screens.isShowing()) {
        screens.render();
    } else if (screen) {
        screen->render();
    } else if (!appStarted) {
        engine.getFrames().markIncomplete();
    }
}

} // namespace haylen::content
