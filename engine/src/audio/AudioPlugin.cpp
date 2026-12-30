#include "haylen/audio/AudioPlugin.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "audio/DecodersService.hpp"
#include "audio/EffectsService.hpp"
#include "audio/HrtfFile.hpp"
#include "audio/MixerService.hpp"
#include "audio/SessionService.hpp"
#include "audio/SoundData.hpp"
#include "audio/SoundsService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/DecodersClient.hpp"
#include "haylen/audio/EffectFactory.hpp"
#include "haylen/audio/EffectsClient.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundsClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/platform/AudioSessionClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::audio {

AudioPlugin::AudioPlugin(Mixer::Setup platformSetup) : setup(std::move(platformSetup)), mixerService(std::make_unique<MixerService>()), decodersService(std::make_unique<DecodersService>(decoders)), effectsService(std::make_unique<EffectsService>()), soundsService(std::make_unique<SoundsService>(decoders)), sessionService(std::make_unique<SessionService>()) {}

AudioPlugin::~AudioPlugin() = default;

void AudioPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.audio");
    definition.setName("Audio");
    definition.provide(static_cast<Audio&>(*this));
    definition.provide(decoders);
    definition.provide(MixerClient::kName, mixerService->getObject());
    definition.provide(DecodersClient::kName, decodersService->getObject());
    definition.provide(EffectsClient::kName, effectsService->getObject());
    definition.provide(SoundsClient::kName, soundsService->getObject());
    definition.provide(SessionClient::kName, sessionService->getObject());
    definition.require(input::Input::kService, inputObject, core::PluginDefinition::Need::Optional);
    definition.require(storage::SettingsSectionsClient::kName, sectionsObject, core::PluginDefinition::Need::Optional);
    definition.require(OutputClient::kName, outputObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::AudioSessionClient::kName, systemSessionObject, core::PluginDefinition::Need::Optional);
    definition.hook<&AudioPlugin::advance>(core::Stages::kPlatform);
    definition.hook<&AudioPlugin::update>(core::Stages::kUpdate);
}

void AudioPlugin::start(core::Engine& engine) {
    mixerService->start(core::Owners(engine.getKernel()), engine.getService<Audio>());
    decodersService->start(core::Owners(engine.getKernel()));
    core::TypeRegistry& types = engine.getTypes();
    types.add<Mixer::AudioInterrupted>();
    types.add<Mixer::AudioResumed>();
    types.add<Mixer::AudioRouteChanged>();
    types.add<Mixer::AudioUnlocked>();
    types.add<Mixer::AudioBuffering>();
    types.add<Mixer::AudioPlaybackFailed>();
    EffectFactory::addTypes(types);
    effectsService->start(types, core::Owners(engine.getKernel()));
    types.add<SoundData>();
    soundsService->start(types);

    // The plugins of the decoders, the built-in ones included, start after this one and add the extensions of their formats to the type.
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<audio::SoundData>, std::shared_ptr<audio::SoundData>, audio::SoundData>({
        .name = "sound",
        .extensions = {},
        .options = {"stream"},
        .normalize = [](const core::Json& options) { return core::Json{{"stream", options.value("stream", false)}}; },
        .decode = [this](assets::Manager::Request& request) {
            const Sound sound = readSound(request);
            return std::const_pointer_cast<SoundData>(sound.getData());
        },
        .finalize = [](std::shared_ptr<SoundData> data, const assets::Manager::Request&) { return data; },
        .streams = [](const core::Json& options) { return options.at("stream").get<bool>(); },
        .reload = [this](const std::shared_ptr<SoundData>& data, assets::Manager::Request& request) {
            const Sound fresh = readSound(request);
            data->replace(*fresh.getData());
        },
    }, getLifetime());
    engine.getAssets().addKind<std::shared_ptr<SoundData>, SoundData>("sound", types, [](SoundData& data, const assets::Manager::Request&) {
        return data.shared_from_this();
    }, [](const std::shared_ptr<SoundData>& live, const std::shared_ptr<SoundData>& made, const assets::Manager::Request&) {
        live->replace(*made);
    });
    engine.getAssets().addType<std::shared_ptr<const HrtfSet>, std::shared_ptr<HrtfSet>, HrtfSet>({
        .name = "hrtfSet",
        .extensions = {".hrtf"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return std::make_shared<HrtfSet>(HrtfFile::decode(request.bytes, request.path)); },
        .finalize = [](std::shared_ptr<HrtfSet> decoded, const assets::Manager::Request&) { return decoded; },
        .view = [](std::shared_ptr<HrtfSet> set) { return std::shared_ptr<const HrtfSet>(std::move(set)); },
    }, getLifetime());
    // clang-format on

    // The audio session of the system holds no request until a voice plays, and the output opens once the system took it.
    sessionService->start(engine, core::Owners(engine.getKernel()), engine.getService<Audio>(), platform::AudioSessionClient(systemSessionObject), [this, &engine] { endInterruption(engine); });

    // The audio output of a runtime or a plugin plays the mix in place of the device of the system.
    Mixer::Setup appSetup = setup;
    appSetup.output = OutputClient(outputObject);
    appSetup.device = appSetup.device || appSetup.output.isPresent();
    appSetup.keepsTime = !appSetup.device;
    appSetup.latency = engine.getConfig().audioOutput.latency;
    appSetup.layout = engine.getConfig().audioOutput.channels;
    Mixer& output = openMixer(appSetup, engine.getJobs());
    if (engine.getConfig().audioOutput.limiter) {
        output.addBusEffect(Mixer::kMaster, std::make_shared<Limiter>(Limiter::Settings{}));
    }

    output.setProcessPaused(engine.isPaused());
    output.setHoldingPlays(engine.getSnapshots().isResimulating());
    background = false;
    backgroundPlaying = false;
    focused = true;
    if (engine.getAppState() == core::Engine::AppState::Background) {
        enterBackground(engine);
    }

    applyMute(engine);
    followHeadphones();
    deviceConnection = core::ScopedConnection(output.deviceEventReceived.connect([this, &engine](Mixer::DeviceEvent deviceEvent) { handleDeviceEvent(engine, deviceEvent); }));
    bufferingConnection = core::ScopedConnection(output.bufferingChanged.connect([&engine](const Mixer::AudioBuffering& change) { engine.getEvents().emit(change); }));
    failureConnection = core::ScopedConnection(output.playbackFailed.connect([&engine](const Mixer::AudioPlaybackFailed& failure) { engine.getEvents().emit(failure); }));

    // The mixer follows the facts of the platform before the listeners of the app hear them, so what they read of the audio is already true. Because iOS does not always report the end of an interruption, one that the audio device reported ends whenever the app becomes active again, as Apple recommends, while the platform always tells when the app has the audio focus again, and an output that the system refused tries to open again then. A reset of the audio services of the system, such as the media services of iOS, leaves the device silent, so the output opens again.
    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options first{.priority = core::EventBus::kBeforeApp};
    listeners.add(events.on<core::Engine::Paused>([&output](const core::Engine::Paused&, core::EventBus::Event&) { output.setProcessPaused(true); }, first));
    listeners.add(events.on<core::Engine::Unpaused>([&output](const core::Engine::Unpaused&, core::EventBus::Event&) { output.setProcessPaused(false); }, first));
    // clang-format off
    listeners.add(events.on<core::Engine::AppActive>([this, &engine](const core::Engine::AppActive&, core::EventBus::Event&) {
        leaveBackground();
        applyMute(engine);
        followHeadphones();
        if (focused) {
            endInterruption(engine);
        }
    }, first));
    listeners.add(events.on<core::Engine::AppInactive>([this, &engine](const core::Engine::AppInactive&, core::EventBus::Event&) {
        leaveBackground();
        applyMute(engine);
    }, first));
    listeners.add(events.on<core::Engine::AppBackground>([this, &engine](const core::Engine::AppBackground&, core::EventBus::Event&) {
        enterBackground(engine);
        applyMute(engine);
    }, first));
    listeners.add(events.on<core::Engine::AudioFocusChanged>([this, &engine](const core::Engine::AudioFocusChanged& changed, core::EventBus::Event&) {
        focused = changed.focused;
        handleDeviceEvent(engine, focused ? Mixer::DeviceEvent::InterruptionEnded : Mixer::DeviceEvent::InterruptionBegan);
    }, first));
    // clang-format on
    listeners.add(events.on<core::Engine::AudioServicesReset>([&output](const core::Engine::AudioServicesReset&, core::EventBus::Event&) { output.restartOutput(); }, first));

    // A sound that a step plays already played when the step ran the first time, so the steps that play again after a restore start none.
    listeners.add(events.on<core::Snapshots::ResimulationChanged>([&output](const core::Snapshots::ResimulationChanged& changed, core::EventBus::Event&) { output.setHoldingPlays(changed.resimulating); }, first));

    const storage::SettingsSectionsClient sections(sectionsObject);
    if (sections.isPresent()) {
        // clang-format off
        settings.emplace("audio", [this, &output](core::Json stored) {
            storedBuses = captureBuses(output, std::move(stored));
            return storedBuses;
        }, [this, &output](const core::Json& stored) {
            applyBuses(output, stored);
            storedBuses = stored;
        });
        // clang-format on
        settings->add(sections, getOwner());
        busConnection = core::ScopedConnection(output.busAdded.connect([this, &output](Mixer::BusId bus) { applyBus(output, bus, storedBuses); }));
    }
}

// A streamed sound keeps the reader of its file, and a decoded one reads the bytes of the file that the manager read whole.
Sound AudioPlugin::readSound(assets::Manager::Request& request) const {
    if (request.reader) {
        return Sound::stream(decoders, std::move(request.reader), request.path);
    }

    auto bytes = std::make_shared<const std::vector<std::uint8_t>>(std::move(request.bytes));
    return Sound::decode(decoders, std::make_shared<io::MemoryReader>(std::move(bytes)), request.path);
}

core::Json AudioPlugin::readGroup(const core::Json& stored, std::string_view group, core::Json::value_t type) {
    core::Json values = storage::JsonSettingsSection::readField(stored, "audio", group, core::Json::value_t::object);
    if (values.is_null()) {
        return core::Json::object();
    }

    const std::string section = std::format("audio.{}", group);
    for (const auto& [bus, value] : values.items()) {
        static_cast<void>(storage::JsonSettingsSection::readField(values, section, bus, type));
    }

    return values;
}

core::Json AudioPlugin::captureBuses(const Mixer& source, core::Json stored) {
    core::Json volumes = readGroup(stored, kVolumes, core::Json::value_t::number_float);
    core::Json muted = readGroup(stored, kMuted, core::Json::value_t::boolean);
    for (const Mixer::BusId bus : source.getBuses()) {
        const std::string& name = source.getBusName(bus);
        volumes[name] = core::JsonNumber::fromFloat(source.getBusVolume(bus));
        muted[name] = source.isBusMuted(bus);
    }

    stored[kVolumes] = std::move(volumes);
    stored[kMuted] = std::move(muted);
    return stored;
}

void AudioPlugin::applyBuses(Mixer& target, const core::Json& stored) {
    const core::Json buses{{kVolumes, readGroup(stored, kVolumes, core::Json::value_t::number_float)}, {kMuted, readGroup(stored, kMuted, core::Json::value_t::boolean)}};
    for (const Mixer::BusId bus : target.getBuses()) {
        applyBus(target, bus, buses);
    }
}

void AudioPlugin::applyBus(Mixer& target, Mixer::BusId bus, const core::Json& stored) {
    const std::string& name = target.getBusName(bus);
    if (const auto volumes = stored.find(kVolumes); volumes != stored.end() && volumes->contains(name)) {
        target.setBusVolume(bus, core::JsonNumber::toFloat(volumes->at(name)));
    }

    if (const auto muted = stored.find(kMuted); muted != stored.end() && muted->contains(name)) {
        target.setBusMuted(bus, muted->at(name).get<bool>());
    }
}

// Browsers keep the output locked until the user interacts with the page, so an app can show a sound hint until it plays. Most sounds of an app that was quiet answer the person, so the first press already starts an output that rests, before the sound that the app plays for it.
void AudioPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    mixerService->update(engine);
    const Mixer::OutputState current = getMixer().getOutputState();
    const auto* const input = engine.findService<input::Input>();
    if (current == Mixer::OutputState::Running && input != nullptr && input->isActive()) {
        getMixer().resumeOutput();
    }

    if (std::exchange(outputState, current) == Mixer::OutputState::Locked && current == Mixer::OutputState::Running) {
        engine.getEvents().emit(Mixer::AudioUnlocked{});
    }
}

void AudioPlugin::stop(core::Engine& engine) {
    sessionService->stop();
    mixerService->stop();
    decodersService->stop();
    effectsService->stop();
    listeners.clear();
    deviceConnection.disconnect();
    bufferingConnection.disconnect();
    failureConnection.disconnect();
    busConnection.disconnect();
    storedBuses = core::Json::object();
    settings.reset();

    endMixer(engine.getJobs());
}

// The mixer moves its fades and its positional voices by the time that passed in every frame, also in one that updates nothing of the app, and the output follows the app state that the platform reported before this stage.
void AudioPlugin::advance(core::Engine& engine, const core::Plugin::StageContext&) {
    Mixer& output = getMixer();
    output.update(static_cast<float>(engine.getClock().getUnscaledDelta()));
    sessionService->update();
    followBackground(engine);
    applyMute(engine);

    if (output.getOutputState() != outputState) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void AudioPlugin::setBackground(core::Engine& engine, bool value) {
    engine.setBackgroundAudio(value);
    followBackground(engine);
}

// The system gives the sound back to an app that is active and to one in the background that plays there, such as a music player whose phone call ended while the person uses another app. Any other app takes it back once it is active. The end that the audio device reports leaves an app without the audio focus as it is.
void AudioPlugin::handleDeviceEvent(core::Engine& engine, Mixer::DeviceEvent deviceEvent) {
    switch (deviceEvent) {
    case Mixer::DeviceEvent::InterruptionBegan:
        beginInterruption(engine);
        break;
    case Mixer::DeviceEvent::InterruptionEnded:
        if (focused && (engine.getAppState() == core::Engine::AppState::Active || (background && engine.isBackgroundAudio()))) {
            endInterruption(engine);
        }

        break;
    case Mixer::DeviceEvent::RouteChanged:
        followHeadphones();
        engine.getEvents().emit(Mixer::AudioRouteChanged{});
        break;
    }
}

// The route changes while the app is away without a word to an output that stopped, so the headphones are asked again whenever the app comes back.
void AudioPlugin::followHeadphones() {
    if (setup.route.isPresent()) {
        getMixer().setHeadphones(setup.route.getHeadphones());
    }
}

void AudioPlugin::beginInterruption(core::Engine& engine) {
    Mixer& output = getMixer();
    if (output.isInterrupted()) {
        return;
    }

    output.beginInterruption();
    engine.getEvents().emit(Mixer::AudioInterrupted{});
}

void AudioPlugin::endInterruption(core::Engine& engine) {
    focused = true;
    Mixer& output = getMixer();
    const bool interrupted = output.isInterrupted();
    if (interrupted) {
        sessionService->reapply();
    }

    output.endInterruption();

    if (interrupted) {
        engine.getEvents().emit(Mixer::AudioResumed{});
    }
}

// The output stops in the background unless the app plays there, and then it plays while a voice plays, so a platform that runs such apps, as iOS does, suspends the app once its sound ended or paused.
void AudioPlugin::enterBackground(const core::Engine& engine) {
    background = true;
    backgroundPlaying = engine.isBackgroundAudio();
    if (!backgroundPlaying) {
        getMixer().suspendOutput();
    }
}

void AudioPlugin::leaveBackground() {
    if (!std::exchange(background, false)) {
        return;
    }

    backgroundPlaying = false;
    getMixer().resumeOutput();
}

// A voice that starts again in the background, such as from the controls of the lock screen, brings the output back, and an app that stops playing in the background stops it at once.
void AudioPlugin::followBackground(const core::Engine& engine) {
    if (!background) {
        return;
    }

    // An interruption pauses the voices, so an app that played when it began waits for its end with the output that it had.
    const bool waiting = backgroundPlaying && getMixer().isInterrupted();
    const bool playing = engine.isBackgroundAudio() && (waiting || getMixer().isPlaying());
    if (playing == backgroundPlaying) {
        return;
    }

    backgroundPlaying = playing;
    if (playing) {
        getMixer().resumeOutput();
        return;
    }

    getMixer().suspendOutput();
}

// Covered content never plays under native UI, whatever the lifecycle options say, and the option `muteOnFocusLoss` also silences an app that is not active.
void AudioPlugin::applyMute(const core::Engine& engine) {
    const bool inactive = engine.getAppState() != core::Engine::AppState::Active;
    const bool mute = engine.isAppCovered() || (engine.getLifecycle().muteOnFocusLoss && inactive);
    if (mute != getMixer().isOutputMuted()) {
        getMixer().setOutputMuted(mute);
    }
}

} // namespace haylen::audio
