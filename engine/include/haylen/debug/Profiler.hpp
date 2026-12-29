#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/debug/ProfileSample.hpp"
#include "haylen/debug/TraceRecorder.hpp"

namespace haylen::debug {

// Measures named CPU scopes on the frame thread. Scopes with the same name under the same parent add up within a frame, and a short history of frame times feeds graphs. A frame time is the work between `beginFrame` and `endFrame`, while the frame rate comes from the intervals at which the display showed the frames, which the platform reports and which hold the wait for the display and the frames it missed.
class Profiler final {
  public:
    // Returns the current time in seconds. Without one, the profiler reads the steady clock.
    using Clock = std::function<double()>;

    // A scope that closed, which the sinks receive: its name, how many scopes it closed inside, when it opened and how long it lasted, in seconds of the clock of the profiler.
    struct Zone {
        std::string_view name;
        std::uint32_t depth = 0;
        double start = 0.0;
        double seconds = 0.0;
    };

    // The frames that the history keeps by default, the newest ones.
    static constexpr std::size_t kHistoryFrames = 240;

    explicit Profiler(std::size_t historySize = kHistoryFrames, Clock source = {});

    // Measures with the clock from now on, such as one of fixed steps that makes every frame show the same times. An empty clock reads the steady clock.
    void setClock(Clock value);

    // Starts a frame that the display showed `shownSeconds` after the one before, where zero records no interval, such as for the first frame.
    void beginFrame(double shownSeconds);
    void endFrame();

    // Leaves the time from the pause to the resume out of the frame time, such as while the app around an embedded app runs its own frame before the frame of the embedded app ends.
    void pauseFrame();
    void resumeFrame();

    void beginScope(std::string_view name);
    void endScope();

    // Opens and closes the scopes of app scripts. Closing refuses a scope that the engine opened, so a script that closes more scopes than it opened never closes the scope it runs in.
    void beginScriptScope(std::string_view name);
    void endScriptScope();

    // Closes every scope open at the depth or deeper, which does nothing when app code already closed them.
    void endScopesTo(std::size_t depth) noexcept;
    [[nodiscard]] std::size_t getDepth() const noexcept {
        return open.size();
    }

    // The name of the innermost open scope that the engine opened, such as `update`, or an empty text outside every such scope.
    [[nodiscard]] std::string_view getScopeName() const noexcept;

    // The scopes of the last finished frame, parents before their children.
    [[nodiscard]] std::span<const ProfileSample> getLastFrame() const noexcept {
        return {finished.data(), finishedCount};
    }

    // The seconds that the running frame has worked so far, or 0 between frames.
    [[nodiscard]] double getElapsedSeconds() const;

    // The seconds that the engine and the app worked on the last frame, and on the frames of the history on average.
    [[nodiscard]] double getLastFrameTime() const noexcept {
        return lastFrameTime;
    }
    [[nodiscard]] double getAverageFrameTime() const noexcept;

    // The frames per second over the history, or 0 before the second frame.
    [[nodiscard]] double getFramesPerSecond() const noexcept;

    // Fills `frames` with the frame times of the history in seconds, oldest first, in the storage it holds, so a reader that keeps the vector allocates nothing once it grew.
    void readFrameHistory(std::vector<float>& frames) const;

    // Hands every scope that closes from now on to the sink, until the owner ends. The sink runs on the frame thread where the scope closes, so it neither throws nor opens or closes scopes.
    core::Connection addSink(std::function<void(const Zone&)> sink, core::Lifetime owner);

    // Records every scope that closes and every frame into the recorder, until it is set to null.
    void setTraceRecorder(std::shared_ptr<TraceRecorder> value) noexcept {
        tracer = std::move(value);
    }
    [[nodiscard]] const std::shared_ptr<TraceRecorder>& getTraceRecorder() const noexcept {
        return tracer;
    }

  private:
    struct OpenScope {
        int sample = 0;
        double start = 0.0;
        bool script = false;
    };

    [[nodiscard]] static double getSteadySeconds();

    Clock clock;
    std::shared_ptr<TraceRecorder> tracer;
    core::Signal<const Zone&> sinks;
    // The samples of a frame keep their storage for the frames after it, which use the first entries, so a frame of the same scopes allocates nothing.
    std::vector<ProfileSample> current;
    std::vector<ProfileSample> finished;
    std::size_t currentCount = 0;
    std::size_t finishedCount = 0;
    std::vector<OpenScope> open;
    std::vector<float> history;
    std::vector<float> intervals;
    std::size_t next = 0;
    std::size_t recorded = 0;
    std::size_t nextInterval = 0;
    std::size_t intervalCount = 0;
    double frameStart = 0.0;
    double pauseStart = 0.0;
    double pausedSeconds = 0.0;
    double lastFrameTime = 0.0;
    bool inFrame = false;
};

} // namespace haylen::debug
