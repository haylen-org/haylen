#include "plugins/AudioPlugin.hpp"

#include <memory>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::plugins {

void AudioPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.audio");
    definition.setName("Audio");
    definition.provide(*this);
    definition.hook<&AudioPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&AudioPlugin::update>(core::Stages::kUpdate);
}

void AudioPlugin::start(core::Engine& engine) {
    core::TypeRegistry& types = engine.getTypes();
    types.add<audio::Mixer::AudioInterrupted>();
    types.add<audio::Mixer::AudioResumed>();
    types.add<audio::Mixer::AudioRouteChanged>();
    types.add<audio::Mixer::AudioUnlocked>();

    // clang-format off
    engine.getAssets().addType<std::shared_ptr<audio::SoundData>>({
        .name = "sound",
        .extensions = {".wav", ".ogg", ".mp3", ".flac"},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {"stream"}, "sound options");
            return core::Json{{"stream", options.value("stream", false)}};
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            const audio::Sound sound = request.reader ? audio::Sound::stream(std::move(request.reader)) : audio::Sound::decode(request.bytes);
            return std::const_pointer_cast<audio::SoundData>(sound.getData());
        },
        .finalize = [](std::shared_ptr<void> decoded, const assets::Manager::Request&) { return decoded; },
        .streams = [](const core::Json& options) { return options.at("stream").get<bool>(); },
        .reload = [](const std::shared_ptr<void>& asset, assets::Manager::Request& request) {
            const audio::Sound fresh = request.reader ? audio::Sound::stream(std::move(request.reader)) : audio::Sound::decode(request.bytes);
            std::static_pointer_cast<audio::SoundData>(asset)->replace(*fresh.getData());
        },
    }, [](const std::shared_ptr<void>& asset) { return std::static_pointer_cast<audio::SoundData>(asset); }, getLifetime());
    // clang-format on

    audio::Mixer& output = engine.getAudio();
    mixer = &output;
    output.setProcessPaused(engine.isPaused());
    deviceConnection = core::ScopedConnection(output.deviceEventReceived.connect([this, &engine](audio::Mixer::DeviceEvent deviceEvent) { handleDeviceEvent(engine, deviceEvent); }));

    // The mixer follows the facts of the platform before the listeners of the app hear them, so what they read of the audio is already true. Because iOS does not always report the end of an interruption, the audio comes back whenever the app becomes active again, as Apple recommends, and an output that the system refused tries to open again then. A reset of the audio services of the system, such as the media services of iOS, leaves the device silent, so the output opens again.
    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options first{.priority = core::EventBus::kBeforeApp};
    listeners.add(events.on<core::Engine::Paused>([&output](const core::Engine::Paused&, core::EventBus::Event&) { output.setProcessPaused(true); }, first));
    listeners.add(events.on<core::Engine::Unpaused>([&output](const core::Engine::Unpaused&, core::EventBus::Event&) { output.setProcessPaused(false); }, first));
    listeners.add(events.on<core::Engine::AppActive>([this, &engine](const core::Engine::AppActive&, core::EventBus::Event&) { endInterruption(engine); }, first));
    listeners.add(events.on<core::Engine::InterruptionBegan>([this, &engine](const core::Engine::InterruptionBegan&, core::EventBus::Event&) { handleDeviceEvent(engine, audio::Mixer::DeviceEvent::InterruptionBegan); }, first));
    listeners.add(events.on<core::Engine::InterruptionEnded>([this, &engine](const core::Engine::InterruptionEnded&, core::EventBus::Event&) { handleDeviceEvent(engine, audio::Mixer::DeviceEvent::InterruptionEnded); }, first));
    listeners.add(events.on<core::Engine::AudioServicesReset>([&output](const core::Engine::AudioServicesReset&, core::EventBus::Event&) { output.restartOutput(); }, first));
}

// Browsers keep the output locked until the user interacts with the page, so an app can show a sound hint until it plays.
void AudioPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    const audio::Mixer::OutputState current = engine.getAudio().getOutputState();
    if (std::exchange(outputState, current) == audio::Mixer::OutputState::Locked && current == audio::Mixer::OutputState::Running) {
        engine.getEvents().emit(audio::Mixer::AudioUnlocked{});
    }
}

void AudioPlugin::stop(core::Engine&) {
    listeners.clear();
    deviceConnection.disconnect();
    mixer = nullptr;
}

void AudioPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool AudioPlugin::isMoving() const {
    return mixer != nullptr && mixer->getOutputState() != outputState;
}

void AudioPlugin::handleDeviceEvent(core::Engine& engine, audio::Mixer::DeviceEvent deviceEvent) {
    switch (deviceEvent) {
    case audio::Mixer::DeviceEvent::InterruptionBegan:
        beginInterruption(engine);
        break;
    case audio::Mixer::DeviceEvent::InterruptionEnded:
        if (engine.getAppState() == core::Engine::AppState::Active) {
            endInterruption(engine);
        }

        break;
    case audio::Mixer::DeviceEvent::RouteChanged:
        engine.getEvents().emit(audio::Mixer::AudioRouteChanged{});
        break;
    }
}

void AudioPlugin::beginInterruption(core::Engine& engine) {
    audio::Mixer& output = engine.getAudio();
    if (output.isInterrupted()) {
        return;
    }

    output.beginInterruption();
    engine.getEvents().emit(audio::Mixer::AudioInterrupted{});
}

void AudioPlugin::endInterruption(core::Engine& engine) {
    audio::Mixer& output = engine.getAudio();
    const bool interrupted = output.isInterrupted();
    output.endInterruption();

    if (interrupted) {
        engine.getEvents().emit(audio::Mixer::AudioResumed{});
    }
}

} // namespace haylen::plugins
