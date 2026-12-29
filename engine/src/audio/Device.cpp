#include "audio/Device.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <span>
#include <thread>
#include <utility>

#include "audio/ChannelMap.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/port/Contract.hpp"

namespace haylen::audio {

Device::Device(const Mixer::Setup& value) : setup(value), channelLimit(getChannelLimit(value)) {
    if (!setup.device) {
        return;
    }

    routeChanges = getRouteChanges();
    connect(true);
}

Device::~Device() {
    stop();
    disconnect();

    if (opening != nullptr) {
        thread.post([given = std::move(opening)] { close(*given); });
    }

    if (!thread.finish(kCloseSeconds)) {
        core::Log::warning("The system did not close the audio output in time, so it closes once the system answers.");
    }
}

void Device::start(ma_engine& source, TapSet& listeners) {
    engine = &source;
    taps = &listeners;
    apply();
}

void Device::stop() noexcept {
    pause();
    engine = nullptr;
    running = false;
    advancing = false;
}

void Device::suspend() {
    suspended = true;
    apply();
}

void Device::resume() {
    suspended = false;
    apply();
}

void Device::rest() {
    resting = true;
    apply();
}

void Device::wake() {
    if (std::exchange(resting, false)) {
        apply();
    }
}

float Device::getQuietSeconds() const noexcept {
    const bool rests = started && setup.latency != OutputSettings::Latency::Low && !isLocked() && (!connection->hosted || connection->hosted->canRest());
    return rests ? static_cast<float>(connection->quietFrames.load(std::memory_order_relaxed)) / static_cast<float>(connection->device.sampleRate) : 0.0F;
}

void Device::interrupt() {
    interrupted = true;
    apply();
}

void Device::endInterruption() {
    // An output that played warns when the system refuses it now, and an output that was unavailable already tries again quietly. An opening that waits for the system goes on.
    if (setup.device && opening == nullptr && (interrupted || connection == nullptr)) {
        const bool played = connection != nullptr;
        disconnect();
        connect(played);
    }

    interrupted = false;
    apply();
}

void Device::setVoice(bool value) {
    if (setup.voice == value) {
        return;
    }

    setup.voice = value;
    restart();
}

void Device::restart() {
    if (setup.device && opening == nullptr) {
        const bool played = connection != nullptr;
        disconnect();
        connect(played);
    }

    apply();
}

void Device::update(float deltaSeconds) {
    checkStart();
    checkFailure();
    checkRoute();
    checkInterruption();

    if (opening == nullptr) {
        retry(deltaSeconds);
        return;
    }

    {
        const std::scoped_lock lock(opening->mutex);
        if (!opening->finished) {
            waited += deltaSeconds;
            if (waited >= kAnswerSeconds && !warnedWaiting) {
                warnedWaiting = true;
                core::Log::warning("The audio output does not answer, so the app runs without sound until the system opens it.");
            }

            return;
        }
    }
    take();
}

// The system may refuse to start an output that it opened, such as during a call. A lost output that it refuses closes, so it opens again with the next attempt.
void Device::checkStart() {
    if (!started || !starting->answered) {
        return;
    }

    if (const ma_result result = starting->result; result != MA_SUCCESS) {
        pause();
        if (lost) {
            disconnect();
            return;
        }

        core::Log::warning("The audio output could not start, so the app runs without sound until it resumes again. {}", describe(toProblem(result)));
        return;
    }

    if (std::exchange(lost, false)) {
        core::Log::info("The audio output is back, and the app plays sound again.");
    }
}

// An output that failed after it opened leaves the app without sound, as one that the system refuses while it opens does, until the output opens again, once its route moves or the app comes back.
void Device::checkFailure() {
    if (connection == nullptr || !connection->hosted) {
        return;
    }

    const std::optional<std::string> reason = connection->hosted->getFailure();
    if (!reason) {
        return;
    }

    core::Log::warning("The audio output stopped working, so the app runs without sound until the system allows it again. {}", *reason);
    disconnect();
}

// A device that lost its speakers and found no others stops by itself, such as a computer whose only headset is unplugged or a phone whose new route opens no stream, and one whose sound server ended still counts as started and only asks for no more frames. A frame that took long, such as after the computer slept, counts as a short one, so the device has the time to ask. The mixer checks once it handled the events of the frame, since an interruption stops the device the same way and says so.
void Device::checkLoss(float deltaSeconds) {
    if (!started || !starting->answered || connection->hosted) {
        return;
    }

    const std::uint32_t blocks = connection->blocks.load(std::memory_order_relaxed);
    idle = blocks == playedBlocks ? idle + std::min(deltaSeconds, kIdleFrameSeconds) : 0.0F;
    playedBlocks = blocks;
    if (idle < kIdleSeconds && ma_device_get_state(&connection->device) != ma_device_state_stopped) {
        return;
    }

    core::Log::warning("The audio output went away, so the app runs without sound until the system offers one again. {}", describe(Problem::NoDevice));
    disconnect();
    lost = true;
    waited = 0.0F;
}

// The system tells no one that speakers came back to an output that closed, so a lost output asks again.
void Device::retry(float deltaSeconds) {
    if (!lost || !running || connection != nullptr) {
        return;
    }

    waited += deltaSeconds;
    if (waited >= kRetrySeconds) {
        connect(false);
    }
}

// The audio output of a host tells the channels of its route, which it may learn only after it opened, such as a page that reads its speakers from the audio context that its first output made, and counts the moves of its route, such as to headphones that the person plugs in. The route of the platform counts the moves that the system output does not report itself, such as headphones that the person plugs into the jack of the same sound card. A move reaches the app as a route change, as those of the system output do, whose handling opens the output again where the mix plays other channels on the new speakers, while the first speakers that the output of a host learns open it again without one, since the app heard no route before them.
void Device::checkRoute() {
    if (!setup.device) {
        return;
    }

    const std::uint32_t changes = getRouteChanges();
    if (changes != routeChanges) {
        routeChanges = changes;
        report(Mixer::DeviceEvent::RouteChanged);
        return;
    }

    if (setup.output.isPresent() && connection != nullptr && hasOtherRoute()) {
        restart();
    }
}

// The playback of a host tells whether the system holds its sound, and each change of that is an interruption that begins or ends, as the outputs of the system report theirs.
void Device::checkInterruption() {
    if (connection == nullptr || !connection->hosted) {
        return;
    }

    const bool holds = connection->hosted->isInterrupted();
    if (holds != held) {
        held = holds;
        report(holds ? Mixer::DeviceEvent::InterruptionBegan : Mixer::DeviceEvent::InterruptionEnded);
    }
}

std::uint32_t Device::getRouteChanges() const noexcept {
    return setup.output.isPresent() ? setup.output.getRouteChanges() : setup.route.getChanges();
}

std::uint32_t Device::getRouteChannels() const noexcept {
    return setup.output.isPresent() ? setup.output.getRouteChannels() : setup.route.getChannels();
}

// The mix plays the channels of its layout or those of the route, whichever are fewer, so a route with other speakers matters once the mix would play other channels on them.
bool Device::hasOtherRoute() const noexcept {
    if (connection->routeChannels == 0) {
        return false;
    }

    const std::uint32_t channels = getRouteChannels();
    return std::min(channels, channelLimit) != std::min(connection->routeChannels, channelLimit);
}

// Speakers that the person plugs in again are the one sign that an output that failed or was refused may play, since the app stays active meanwhile.
void Device::followRoute() {
    if (connection == nullptr) {
        restart();
        return;
    }

    if (connection->routeChannels != 0) {
        if (hasOtherRoute()) {
            restart();
        }

        return;
    }

    if (setup.layout) {
        return;
    }

    const ma_device& device = connection->device;
    const ma_uint32 channels = device.playback.internalChannels;
    const bool same = channels == device.playback.channels && ma_channel_map_is_equal(device.playback.internalChannelMap, device.playback.channelMap, channels) == MA_TRUE;
    if (!same) {
        restart();
    }
}

void Device::report(Mixer::DeviceEvent event) {
    const std::scoped_lock lock(shared->mutex);
    shared->events.push_back(event);
}

std::vector<Mixer::DeviceEvent> Device::takeEvents() {
    const std::scoped_lock lock(shared->mutex);
    return std::exchange(shared->events, {});
}

void Device::onData(ma_device* playback, void* output, const void*, ma_uint32 frames) {
    // clang-format off
    platform::BoundaryGuard::runRealtime(__func__, [&] {
        Connection& target = *static_cast<Connection*>(playback->pUserData);
        target.blocks.fetch_add(1, std::memory_order_relaxed);
        const Reading reading(target);
        ma_engine* source = target.engine;
        if (source != nullptr) {
            ma_engine_read_pcm_frames(source, output, frames, nullptr);
            const float* const samples = static_cast<const float*>(output);
            target.taps->deliver(Mixer::kMaster, samples, frames);
            const bool quiet = isQuiet({samples, static_cast<std::size_t>(frames) * playback->playback.channels});
            target.quietFrames.store(quiet ? target.quietFrames.load(std::memory_order_relaxed) + frames : 0, std::memory_order_relaxed);
        } else {
            std::fill_n(static_cast<float*>(output), static_cast<std::size_t>(frames) * playback->playback.channels, 0.0F);
        }
    });
    // clang-format on
}

bool Device::isQuiet(std::span<const float> samples) noexcept {
    return std::ranges::all_of(samples, [](float sample) { return std::abs(sample) < kInaudible; });
}

void Device::onNotification(const ma_device_notification* notification) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        Shared& target = *static_cast<Connection*>(notification->pDevice->pUserData)->shared;
        std::optional<Mixer::DeviceEvent> event;
        switch (notification->type) {
        case ma_device_notification_type_interruption_began:
            event = Mixer::DeviceEvent::InterruptionBegan;
            break;
        case ma_device_notification_type_interruption_ended:
            event = Mixer::DeviceEvent::InterruptionEnded;
            break;
        case ma_device_notification_type_rerouted:
            event = Mixer::DeviceEvent::RouteChanged;
            break;
        default:
            return;
        }
        const std::scoped_lock lock(target.mutex);
        target.events.push_back(*event);
    });
    // clang-format on
}

void Device::open(Connection& target, const Mixer::Setup& setup) {
    std::optional<Refusal> refusal = initialize(target, setup);
    const std::scoped_lock lock(target.mutex);
    target.finished = true;
    target.opened = !refusal;
    target.refusal = std::move(refusal);
}

std::optional<Device::Refusal> Device::initialize(Connection& target, const Mixer::Setup& setup) {
    // The audio session of the system belongs to `haylen.platform.AudioSession`, which the audio plugin applies before the output opens, so the context leaves the category and the activation of the iOS audio session alone, and other platforms have none.
    ma_context_config contextConfig = ma_context_config_init();
    contextConfig.coreaudio.sessionCategory = ma_ios_session_category_none;
    contextConfig.coreaudio.noAudioSessionActivate = MA_TRUE;
    contextConfig.coreaudio.noAudioSessionDeactivate = MA_TRUE;

    // The audio output that the host gives is the only one the context tries.
    const ma_backend custom = ma_backend_custom;
    const bool hosted = setup.output.isPresent();
    if (hosted) {
        target.hosted.emplace(setup.output, setup.latency);
        target.hosted->configure(contextConfig);
    }

    if (const ma_result result = ma_context_init(hosted ? &custom : nullptr, hosted ? 1U : 0U, &contextConfig, &target.context); result != MA_SUCCESS) {
        return refuse(result);
    }

    // The audio library plays into nothing where it finds no sound system, while the mixer keeps time by itself and the app hears that it has no output.
    if (target.context.backend == ma_backend_null) {
        ma_context_uninit(&target.context);
        return refuse(MA_NO_DEVICE);
    }

    if (hosted) {
        target.routeChannels = setup.output.getRouteChannels();
    } else if (setup.route.isPresent()) {
        requestRoute(target, setup);
    }

    // A mix with a layout of its own names its speakers, which the device converts to those of the output, and a mix that follows the output asks for the channels of the output itself.
    std::array<ma_channel, MA_MAX_CHANNELS> map{};
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    if (setup.layout) {
        const ChannelLayout layout(*setup.layout);
        ChannelMap::write(layout, map);
        config.playback.channels = layout.getChannels();
        config.playback.pChannelMap = map.data();
    }

    config.sampleRate = setup.sampleRate;
    config.dataCallback = &Device::onData;
    config.notificationCallback = &Device::onNotification;
    config.pUserData = &target;
    config.noPreSilencedOutputBuffer = MA_TRUE;
    config.noClip = MA_TRUE;
    config.performanceProfile = setup.latency == OutputSettings::Latency::PowerSaving ? ma_performance_profile_conservative : ma_performance_profile_low_latency;
    if (setup.latency == OutputSettings::Latency::Low) {
        config.periodSizeInMilliseconds = kLowLatencyPeriodMilliseconds;
    }

    // The voice mode of the session plays the output as the speech of a call, which the usage of AAudio sets once the device opens.
    config.aaudio.usage = setup.voice ? ma_aaudio_usage_voice_communication : ma_aaudio_usage_game;
    config.aaudio.contentType = setup.voice ? ma_aaudio_content_type_speech : ma_aaudio_content_type_sonification;
    if (const ma_result result = ma_device_init(&target.context, &config, &target.device); result != MA_SUCCESS) {
        ma_context_uninit(&target.context);
        if (hosted && !target.hosted->getRefusal().empty()) {
            return Refusal{.problem = Problem::Refused, .reason = target.hosted->getRefusal()};
        }

        return refuse(result);
    }

    return std::nullopt;
}

// An audio session that opens fewer channels than its route has opens the channels of the layout of the mix, or every channel of the route for a mix that follows the output, once the context activated the session. A route that answers no channels opens every channel of the route by itself.
void Device::requestRoute(Connection& target, const Mixer::Setup& setup) {
    target.routeChannels = setup.route.getChannels();
    if (target.routeChannels == 0) {
        return;
    }

    try {
        setup.route.request(std::min(target.routeChannels, getChannelLimit(setup)));
    } catch (const std::exception& error) {
        core::Log::warning("The system did not let the audio output play every channel that the app asked for, so it plays fewer. {}", core::ExceptionText::describe(error));
    }
}

std::uint32_t Device::getChannelLimit(const Mixer::Setup& setup) {
    return setup.layout ? ChannelLayout(*setup.layout).getChannels() : kMaxChannels;
}

Device::Refusal Device::refuse(ma_result result) {
    const Problem problem = toProblem(result);
    return {.problem = problem, .reason = std::string(describe(problem))};
}

Device::Problem Device::toProblem(ma_result result) noexcept {
    switch (result) {
    case MA_NO_BACKEND:
    case MA_NO_DEVICE:
    case MA_DEVICE_TYPE_NOT_SUPPORTED:
    case MA_FAILED_TO_INIT_BACKEND:
    case MA_DOES_NOT_EXIST:
        return Problem::NoDevice;
    case MA_ACCESS_DENIED:
        return Problem::Denied;
    case MA_BUSY:
    case MA_ALREADY_IN_USE:
    case MA_SHARE_MODE_NOT_SUPPORTED:
        return Problem::Busy;
    case MA_FORMAT_NOT_SUPPORTED:
    case MA_INVALID_DEVICE_CONFIG:
        return Problem::UnsupportedFormat;
    case MA_OUT_OF_MEMORY:
        return Problem::OutOfMemory;
    default:
        return Problem::Failed;
    }
}

std::string_view Device::describe(Problem problem) noexcept {
    switch (problem) {
    case Problem::NoDevice:
        return "The system has no audio output to play on. Check that speakers or headphones are connected and turned on in the sound settings of the system.";
    case Problem::Denied:
        return "The system denied the app the audio output. Check the sound and privacy settings of the system.";
    case Problem::Busy:
        return "Another app holds the audio output for itself. Close the apps that keep the audio output to themselves.";
    case Problem::UnsupportedFormat:
        return "The audio output does not play the sample rate or the channels of the app. Check the format of the output in the sound settings of the system.";
    case Problem::OutOfMemory:
        return "The system ran out of memory to open the audio output. Close other apps and open the app again.";
    case Problem::Failed:
    case Problem::Refused:
        break;
    }

    return "The system could not open the audio output. Check the sound settings of the system and that its audio service runs.";
}

bool Device::isLocked() const noexcept {
    return connection != nullptr && connection->hosted && connection->hosted->isLocked();
}

float Device::getLatency() const noexcept {
    if (connection == nullptr) {
        return 0.0F;
    }

    const ma_device& device = connection->device;
    const ma_uint32 rate = device.playback.internalSampleRate;
    return rate > 0 ? static_cast<float>(device.playback.internalPeriodSizeInFrames * device.playback.internalPeriods) / static_cast<float>(rate) : 0.0F;
}

ma_result Device::startOutput(Connection& target) noexcept {
    const ma_result result = ma_device_start(&target.device);
    target.playing = result == MA_SUCCESS;
    return result;
}

void Device::stopOutput(Connection& target) noexcept {
    if (std::exchange(target.playing, false)) {
        ma_device_stop(&target.device);
    }
}

void Device::close(Connection& target) noexcept {
    if (!target.opened) {
        return;
    }

    stopOutput(target);
    ma_device_uninit(&target.device);
    ma_context_uninit(&target.context);
    target.opened = false;
}

void Device::connect(bool warn) {
    auto next = std::make_shared<Connection>();
    next->shared = shared;
    next->voice = setup.voice;
    opening = next;
    resting = false;
    waited = 0.0F;
    warnRefusal = warn;
    warnedWaiting = false;

    thread.post([next, options = setup] { open(*next, options); });
    if (!port::Contract::hasThreads()) {
        take();
    }
}

void Device::take() {
    const std::shared_ptr<Connection> done = std::exchange(opening, nullptr);
    waited = 0.0F;
    if (done->refusal) {
        if (warnRefusal && !warnedWaiting) {
            core::Log::warning("The app could not open the audio output, so it runs without sound until the system allows it. {}", done->refusal->reason);
        }

        return;
    }

    if (warnedWaiting) {
        core::Log::info("The audio output answered, and the app plays sound again.");
    }

    connection = done;
    if (connection->voice != setup.voice) {
        disconnect();
        connect(warnRefusal);
        return;
    }

    if (!setup.layout) {
        reported = ChannelMap::read(connection->device.playback.channelMap, connection->device.playback.channels);
    }

    apply();
}

void Device::disconnect() noexcept {
    if (connection == nullptr) {
        return;
    }

    pause();
    thread.post([given = std::move(connection)] { close(*given); });
    connection = nullptr;
    reported.reset();
}

void Device::play() {
    connection->quietFrames = 0;
    connection->taps = taps;
    connection->engine = engine;
    started = true;
    starting = std::make_shared<Start>();
    idle = 0.0F;
    // clang-format off
    thread.post([target = connection, start = starting] {
        start->result = startOutput(*target);
        start->answered = true;
    });
    // clang-format on
}

// The audio thread mixes one block at most between the end of the loan and the end of this wait.
void Device::pause() noexcept {
    if (!std::exchange(started, false)) {
        return;
    }

    connection->engine = nullptr;
    while (connection->reading) {
        std::this_thread::yield();
    }

    thread.post([target = connection] { stopOutput(*target); });
}

// A device that plays other channels than the engine mixes waits until the mix takes its layout.
void Device::apply() {
    advancing = engine != nullptr && !suspended;
    running = advancing && !interrupted;
    const bool matches = connection != nullptr && engine != nullptr && ma_engine_get_channels(engine) == connection->device.playback.channels;
    const bool playing = running && !resting;
    if (connection == nullptr || playing == started || (playing && !matches)) {
        return;
    }

    if (playing) {
        play();
    } else {
        pause();
    }
}

} // namespace haylen::audio
