#pragma once

#include <miniaudio.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "audio/HostedOutput.hpp"
#include "audio/OutputThread.hpp"
#include "audio/TapSet.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Mixer.hpp"

namespace haylen::audio {

// The audio context and playback device of a mixer, or no device at all for a mixer that renders on demand. The output runs while it is neither suspended nor interrupted. The device plays with the game usage of AAudio on Android, or the usage of a call in the voice mode of the audio session, and through the audio output that a runtime or a plugin gives it, such as the `AudioWorklet` output of the page in browsers or the output of a port, and its notifications wait in a queue that the frame thread takes.
// The system may take long to open a device, or never answer, such as an iOS simulator whose audio service hangs, and stopping and closing one waits for the system too, so all of it runs on a thread of its own, one call after another, and the frame thread takes the result in `update`, while the mixer goes on without sound. Browsers have no threads, and the output of the page opens at once. A device that the system refuses, or that does not answer within `kAnswerSeconds`, leaves the output unavailable, and the log warns once.
class Device final {
  public:
    // The seconds of frames that an opening waits for the system before the log says that the output does not answer.
    static constexpr float kAnswerSeconds = 3.0F;

    // The seconds between two attempts to open an output that went away.
    static constexpr float kRetrySeconds = 2.0F;

    // The seconds of frames for which a started device may ask for no sound before it counts as gone, and the most that one frame adds to them.
    static constexpr float kIdleSeconds = 3.0F;
    static constexpr float kIdleFrameSeconds = 0.1F;

    // The period of the device at low latency, which takes the lead over the default of the platform.
    static constexpr ma_uint32 kLowLatencyPeriodMilliseconds = 5;

    // The most channels that a mix plays, those of 7.1, which a mix that follows the output asks the route for.
    static constexpr std::uint32_t kMaxChannels = 8;

    // Why the system did not open or start the output.
    enum class Problem : std::uint8_t {
        NoDevice,
        Denied,
        Busy,
        UnsupportedFormat,
        OutOfMemory,
        Failed,
        Refused,
    };

    // A refusal of the output: its problem and the sentence that says what the person can check, which the audio output of the host writes for `Refused`.
    struct Refusal {
        Problem problem = Problem::Failed;
        std::string reason;
    };

    explicit Device(const Mixer::Setup& value);
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // The seconds that a device which ends waits for its outputs to close, so the next app and the next output of the system never meet one that is half closed. A system that takes longer closes them on the thread that it holds.
    static constexpr std::chrono::seconds kCloseSeconds{2};

    // The loudest sample that counts as silence, half a step of a sample of 16 bits.
    static constexpr float kInaudible = 1.0F / 65536.0F;

    // Starts the output, which reads the engine from then on and hands every block it read to the taps, and `stop` lets the engine go before the mixer destroys it.
    void start(ma_engine& source, TapSet& taps);
    void stop() noexcept;

    void suspend();
    void resume();
    void interrupt();

    // Opens the context and the device again after an interruption, or while the output is unavailable, once the audio plugin activated the audio session of the system again, and restarts the output unless it is suspended.
    void endInterruption();

    // Plays the output as the speech of a call or as the sound of the app, which opens the device again when it changes, at once or after an opening that still waits for the system, since the system takes the usage of the output only when it opens.
    void setVoice(bool value);
    [[nodiscard]] bool isVoice() const noexcept {
        return setup.voice;
    }

    // Opens the context and the device again whatever their state, such as after the system reset its media services, unless an opening still waits for the system.
    void restart();

    // Takes the device of an opening that finished, and counts the seconds an opening waits for the system. The mixer calls it once per frame.
    void update(float deltaSeconds);

    // Leaves the output unavailable when its device stopped by itself or asks for no more sound, so the mixer keeps time, and tries to open it again every `kRetrySeconds`. The mixer calls it once per frame, after it handled the events of the device.
    void checkLoss(float deltaSeconds);

    [[nodiscard]] bool hasDevice() const noexcept {
        return setup.device;
    }

    // Tells whether the mix advances without `render`, through a device or by keeping time.
    [[nodiscard]] bool isSelfRendering() const noexcept {
        return setup.device || setup.keepsTime;
    }
    [[nodiscard]] bool isRunning() const noexcept {
        return running;
    }
    [[nodiscard]] bool isInterrupted() const noexcept {
        return interrupted;
    }

    // Tells whether the system is still opening the device.
    [[nodiscard]] bool isOpening() const noexcept {
        return opening != nullptr;
    }

    // Tells whether an open device plays the output, or plays it again once the output runs or ends its rest.
    [[nodiscard]] bool isAvailable() const noexcept {
        return connection != nullptr && (started || !running || resting);
    }

    // Stops the output while the app plays nothing, so the system lets the audio hardware sleep, and `wake` starts it again. The time of the mix goes on meanwhile, and an output that opens again starts awake.
    void rest();
    void wake();

    // The seconds that the output played nothing that anyone hears, 0 for one that must not rest: while it stops, waits for the person or belongs to an app that asked for low latency, and where the output of the host never rests.
    [[nodiscard]] float getQuietSeconds() const noexcept;

    // Tells whether the time of the mix goes on, which it does until the app goes to the background, also while an interruption holds the output.
    [[nodiscard]] bool isAdvancing() const noexcept {
        return advancing;
    }

    // Tells whether the time of the mix goes on while no device plays it, which leaves the mixer to mix the time that passes.
    [[nodiscard]] bool isSilent() const noexcept {
        return advancing && (setup.device ? !started : setup.keepsTime);
    }

    // Whether the output that runs waits for the user before it plays, as the audio output of the host reports.
    [[nodiscard]] bool isLocked() const noexcept;
    [[nodiscard]] bool isSuspended() const noexcept {
        return suspended || interrupted;
    }

    // The seconds of the periods of the open device, 0 without one.
    [[nodiscard]] float getLatency() const noexcept;

    // The layout of the open output when the mix follows it, which the device plays once the engine mixes in it, or nothing when the mix has a layout of its own or no output is open.
    [[nodiscard]] const std::optional<ChannelLayout>& getReportedLayout() const noexcept {
        return reported;
    }

    // Opens the output again when the route of the output now has other speakers than it opened with and the mix would play other channels on them, or, where neither the route nor the output reports the channels of the route, when the mix follows the output and the device now plays other channels, so the mix takes the new layout once the output answers.
    void followRoute();

    // Queues an event from any thread.
    void report(Mixer::DeviceEvent event);
    [[nodiscard]] std::vector<Mixer::DeviceEvent> takeEvents();

  private:
    // The events of the audio thread and of the system that wait for the frame thread.
    struct Shared {
        std::mutex mutex;
        std::vector<Mixer::DeviceEvent> events;
    };

    // One opening of the context and the device, through the audio output of the host where it gives one, with the usage it asks for, the speech of a call or the sound of the app, and the channels of the route when it opened, 0 where neither the route nor the output reports them. The thread of the outputs shares it with the device, and alone starts, stops and closes it. The audio thread reads the engine while the device lends it, and plays silence otherwise, so the device takes the engine back within the block that the audio thread mixes, however long the system takes to stop the output.
    struct Connection {
        std::shared_ptr<Shared> shared;
        ma_context context{};
        ma_device device{};
        std::mutex mutex;
        bool finished = false;
        bool opened = false;
        bool playing = false;
        std::atomic<ma_engine*> engine = nullptr;
        TapSet* taps = nullptr;
        std::atomic<bool> reading = false;

        // The frames since the last one that anyone could hear, which the audio thread counts.
        std::atomic<std::uint64_t> quietFrames = 0;

        // The count of the blocks that the device asked for.
        std::atomic<std::uint32_t> blocks = 0;
        bool voice = false;
        std::uint32_t routeChannels = 0;
        std::optional<HostedOutput> hosted;
        std::optional<Refusal> refusal;
    };

    // The start of an output, which the thread of the outputs answers with the result of the system.
    struct Start {
        ma_result result = MA_SUCCESS;
        std::atomic<bool> answered = false;
    };

    // Tells that the audio thread reads the engine of the connection while it lives, also when an effect of the mix throws.
    class Reading final {
      public:
        explicit Reading(Connection& target) noexcept : connection(target) {
            connection.reading = true;
        }

        ~Reading() {
            connection.reading = false;
        }

        Reading(const Reading&) = delete;
        Reading& operator=(const Reading&) = delete;

      private:
        Connection& connection;
    };

    static void onData(ma_device* playback, void* output, const void* input, ma_uint32 frames);
    [[nodiscard]] static bool isQuiet(std::span<const float> samples) noexcept;
    static void onNotification(const ma_device_notification* notification) noexcept;

    // Opens the context and the device of the connection.
    static void open(Connection& target, const Mixer::Setup& setup);
    [[nodiscard]] static std::optional<Refusal> initialize(Connection& target, const Mixer::Setup& setup);
    static void requestRoute(Connection& target, const Mixer::Setup& setup);
    [[nodiscard]] static std::uint32_t getChannelLimit(const Mixer::Setup& setup);
    [[nodiscard]] static Refusal refuse(ma_result result);
    [[nodiscard]] static Problem toProblem(ma_result result) noexcept;
    [[nodiscard]] static std::string_view describe(Problem problem) noexcept;
    [[nodiscard]] static ma_result startOutput(Connection& target) noexcept;
    static void stopOutput(Connection& target) noexcept;
    static void close(Connection& target) noexcept;

    // Lends the engine to the output, and takes it back once the audio thread reads it no more, and then the system starts and stops the output on its thread.
    void play();
    void pause() noexcept;

    // Starts an opening, whose refusal the log writes when `warn` is true.
    void connect(bool warn);
    void take();
    void disconnect() noexcept;
    void checkStart();
    void checkFailure();
    void retry(float deltaSeconds);
    void checkRoute();
    void checkInterruption();
    [[nodiscard]] std::uint32_t getRouteChanges() const noexcept;
    [[nodiscard]] std::uint32_t getRouteChannels() const noexcept;
    [[nodiscard]] bool hasOtherRoute() const noexcept;
    void apply();

    Mixer::Setup setup;
    std::uint32_t channelLimit = kMaxChannels;
    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    OutputThread thread;
    ma_engine* engine = nullptr;
    TapSet* taps = nullptr;
    std::shared_ptr<Start> starting;
    std::shared_ptr<Connection> opening;
    std::shared_ptr<Connection> connection;
    std::optional<ChannelLayout> reported;
    std::uint32_t routeChanges = 0;
    // Whether the playback of a host said last that the system holds its sound, also after the app ended the interruption by becoming active again.
    bool held = false;
    float waited = 0.0F;

    // Whether the output stopped by itself after it played, until it opens again.
    bool lost = false;

    // The count of blocks at the last frame, and the seconds since it moved.
    std::uint32_t playedBlocks = 0;
    float idle = 0.0F;
    bool warnRefusal = false;
    bool warnedWaiting = false;
    bool started = false;
    bool suspended = false;
    bool interrupted = false;
    bool running = false;
    bool resting = false;
    bool advancing = false;
};

} // namespace haylen::audio
