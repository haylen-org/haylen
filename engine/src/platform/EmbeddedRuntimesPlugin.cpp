#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/EmbeddedAppsClient.hpp"
#include "platform/EmbeddedAppsService.hpp"

namespace haylen::platform {

EmbeddedRuntimesPlugin::EmbeddedRuntimesPlugin() : apps(std::make_unique<EmbeddedAppsService>()) {}

EmbeddedRuntimesPlugin::~EmbeddedRuntimesPlugin() = default;

void EmbeddedRuntimesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform.embedded-runtimes");
    definition.setName("Embedded runtimes");
    definition.provide(*this);
    definition.provide(EmbeddedAppsClient::kName, apps->getObject());
    definition.require(input::Input::kService, inputObject);
    definition.hook<&EmbeddedRuntimesPlugin::run>(core::Stages::kPreUpdate);
    definition.hook<&EmbeddedRuntimesPlugin::complete>(core::Stages::kEndFrame);
}

// The embedded apps go to the background with the app and come back with it, besides those that the app paused itself.
void EmbeddedRuntimesPlugin::start(core::Engine& engine) {
    owner = &engine;
    apps->start(engine, *this);
    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options options{.priority = core::EventBus::kBeforeApp, .owner = getLifetime()};
    background = core::ScopedConnection(events.on<core::Engine::AppBackground>([this](const core::Engine::AppBackground&, core::EventBus::Event&) { setBackground(true); }, options));
    active = core::ScopedConnection(events.on<core::Engine::AppActive>([this](const core::Engine::AppActive&, core::EventBus::Event&) { setBackground(false); }, options));
    focusGained = core::ScopedConnection(events.on<core::Engine::WindowFocusGained>([this](const core::Engine::WindowFocusGained&, core::EventBus::Event&) { followWindowFocus(true); }, options));
    focusLost = core::ScopedConnection(events.on<core::Engine::WindowFocusLost>([this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { followWindowFocus(false); }, options));
}

void EmbeddedRuntimesPlugin::stop(core::Engine&) {
    background.disconnect();
    active.disconnect();
    focusGained.disconnect();
    focusLost.disconnect();
    apps->stop();
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (const std::shared_ptr<EmbeddedRuntime> runtime = entry.lock()) {
            runtime->destroy();
        }
    }

    runtimes.clear();
    owner = nullptr;
}

std::shared_ptr<EmbeddedRuntime> EmbeddedRuntimesPlugin::create(EmbeddedRuntime::Options options) {
    if (owner == nullptr) {
        throw std::logic_error("The embedded runtimes start with the engine. Make an embedded app once the app started.");
    }

    std::erase_if(runtimes, [](const std::weak_ptr<EmbeddedRuntime>& entry) { return entry.expired(); });
    options.nativeAccess = options.nativeAccess && owner->hasNativeAccess();
    auto runtime = std::make_shared<EmbeddedRuntime>(*owner, ++lastId, std::move(options));
    runtime->setBackground(inBackground);

    runtimes.push_back(runtime);
    return runtime;
}

std::shared_ptr<EmbeddedRuntime> EmbeddedRuntimesPlugin::find(std::uint64_t id) const {
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (std::shared_ptr<EmbeddedRuntime> runtime = entry.lock(); runtime != nullptr && runtime->getId() == id) {
            return runtime;
        }
    }

    return nullptr;
}

std::vector<std::shared_ptr<EmbeddedRuntime>> EmbeddedRuntimesPlugin::getRuntimes() const {
    std::vector<std::shared_ptr<EmbeddedRuntime>> found;
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (std::shared_ptr<EmbeddedRuntime> runtime = entry.lock(); runtime != nullptr && !runtime->isDestroyed()) {
            found.push_back(std::move(runtime));
        }
    }

    return found;
}

// A listener of one embedded app may make, stop or destroy others, so the frame runs the apps that lived as it began. A stopped app runs no frame and keeps the connection of its development session going, and only the apps that run ask for the frames of the app around them.
void EmbeddedRuntimesPlugin::run(core::Engine& engine, const core::Plugin::StageContext&) {
    running.clear();
    bool playing = false;
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (std::shared_ptr<EmbeddedRuntime> runtime = entry.lock(); runtime != nullptr && !runtime->isDestroyed()) {
            playing = playing || runtime->getEngine() != nullptr;
            running.push_back(std::move(runtime));
        }
    }

    const double seconds = engine.getClock().getUnscaledDelta();
    for (const std::shared_ptr<EmbeddedRuntime>& runtime : running) {
        runtime->frame(seconds);
    }

    if (playing) {
        engine.getFrames().requestFrame(getLifetime());
    }

    running.clear();
}

void EmbeddedRuntimesPlugin::complete(core::Engine&, const core::Plugin::StageContext& stage) {
    if (!stage.drawing) {
        return;
    }

    running = getRuntimes();
    for (const std::shared_ptr<EmbeddedRuntime>& runtime : running) {
        runtime->completeFrame();
    }

    running.clear();
}

void EmbeddedRuntimesPlugin::setBackground(bool value) {
    inBackground = value;
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (const std::shared_ptr<EmbeddedRuntime> runtime = entry.lock()) {
            runtime->setBackground(value);
        }
    }
}

// The embedded app that has the input of the player and runs in the foreground loses it with the window, so every key, button and finger that went down in it goes up, and gains it back with the window.
void EmbeddedRuntimesPlugin::followWindowFocus(bool value) {
    const Event event{.type = value ? Event::Type::FocusGained : Event::Type::FocusLost};
    for (const std::weak_ptr<EmbeddedRuntime>& entry : runtimes) {
        if (const std::shared_ptr<EmbeddedRuntime> runtime = entry.lock(); runtime != nullptr && runtime->isFocused() && runtime->getState() == EmbeddedRuntime::State::Running) {
            runtime->handleEvent(event);
        }
    }
}

} // namespace haylen::platform
