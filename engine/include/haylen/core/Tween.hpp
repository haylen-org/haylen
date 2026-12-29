#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/TweenClient.hpp"

namespace haylen::tweens {
class TweenObject;
}

namespace haylen::core {

class PropertyTween;
class Timeline;
class TweenManager;

// Anything that plays over time: a `PropertyTween` that animates values or a `Timeline` that plays other tweens. A tween has a delay, repeats a number of times or forever with restart, ping-pong or incremental loops and an optional pause between loops, and can play, pause, reverse, seek and complete. Times exclude the delay. The manager plays root tweens, and a timeline plays the tweens placed in it.
class Tween : public Connection::Link, public std::enable_shared_from_this<Tween> {
  public:
    // How `complete` moves a tween to its end. Without the callbacks, none of them hears the way there.
    struct Completion {
        bool callbacks = true;
    };

    // The callback `start` runs when the tween starts playing forward after its delay, `update` after every render with the progress, `loop` with the number of the loop that begins, `step` with the index of a timeline step that ends, `complete` when the tween reaches its end in the direction it plays and `cancel` once when the tween ends before it completes.
    struct Callbacks {
        std::function<void()> start{};
        std::function<void(float progress)> update{};
        std::function<void(int loop)> loop{};
        std::function<void(int step)> step{};
        std::function<void()> complete;
        std::function<void()> cancel{};
    };

    ~Tween() override = default;

    Tween(const Tween&) = delete;
    Tween& operator=(const Tween&) = delete;

    void setDelay(double seconds);
    [[nodiscard]] double getDelay() const noexcept {
        return delay;
    }

    // A negative count repeats forever.
    void setRepeatCount(int count) noexcept;
    [[nodiscard]] int getRepeatCount() const noexcept {
        return repeatCount;
    }

    void setLoopMode(tweens::LoopMode value) noexcept {
        loopMode = value;
    }
    [[nodiscard]] tweens::LoopMode getLoopMode() const noexcept {
        return loopMode;
    }

    void setRepeatDelay(float seconds);
    [[nodiscard]] float getRepeatDelay() const noexcept {
        return repeatDelay;
    }

    void setTimeScale(float value);
    [[nodiscard]] float getTimeScale() const noexcept {
        return timeScale;
    }

    // Root tweens run by their process mode and advance with their time source.
    void setProcessMode(ProcessMode value) noexcept {
        processMode = value;
    }
    [[nodiscard]] ProcessMode getProcessMode() const noexcept {
        return processMode;
    }

    // Gives an inheriting tween the mode of its parent, such as the scene that owns it. The manager asks on every update, so the tween follows the parent when its mode changes. Without one, `Inherit` counts as `Pausable`.
    void setParentMode(std::function<ProcessMode()> value) {
        parentMode = std::move(value);
    }

    // Returns the mode the tween runs by: its own, or the one of its parent while it inherits.
    [[nodiscard]] ProcessMode resolveProcessMode() const;

    // The time that advances a root tween: the scaled time of the frames, the real time that ignores the time scale, or the fixed steps of physics.
    using TimeSource = tweens::TweenClient::TimeSource;

    void setTimeSource(TimeSource value) noexcept {
        timeSource = value;
    }
    [[nodiscard]] TimeSource getTimeSource() const noexcept {
        return timeSource;
    }

    // What a root tween does while the system asks for reduced motion. A tween that skips completes at once, and one that repeats forever holds still until the system no longer asks for it.
    void setMotionReduction(MotionReduction value) noexcept {
        motionReduction = value;
    }
    [[nodiscard]] MotionReduction getMotionReduction() const noexcept {
        return motionReduction;
    }

    // A root tween that auto-removes leaves the manager when it completes. Turn it off to replay, reverse or seek a finished tween.
    void setAutoRemove(bool value) noexcept {
        autoRemove = value;
    }
    [[nodiscard]] bool isAutoRemove() const noexcept {
        return autoRemove;
    }

    // Groups the tween with others for `TweenManager::cancelTag`, `pauseTag` and `setTagTimeScale`. It is fixed once the manager plays the tween.
    void setTag(std::string value);
    [[nodiscard]] const std::string& getTag() const noexcept {
        return tag;
    }

    // The manager cancels a root tween whose owner ended at its next update, before it writes again, and runs its cancel callback.
    void setOwner(Lifetime value) noexcept {
        owner = std::move(value);
    }
    [[nodiscard]] const Lifetime& getOwner() const noexcept {
        return owner;
    }

    // A tween lets go of its callbacks once it is cancelled, so what they hold, such as a function that refers back to the tween, goes with it.
    void setCallbacks(Callbacks value) {
        callbacks = std::make_shared<Callbacks>(std::move(value));
    }
    [[nodiscard]] Callbacks& getCallbacks();

    // Plays forward from the current time.
    void play();
    void pause() noexcept;

    // Continues in the current direction.
    void resume() noexcept;

    // Goes back to the start, waits the delay again and plays forward.
    void restart();

    // Plays backwards from the current time and completes at the start.
    void reverse();

    // Jumps to a time without running callbacks. Seeking a timeline renders every tween it passes, and seeking an infinite tween moves within the current loop.
    void seek(double seconds);
    void setProgress(float value);

    // Jumps to the end in the direction the tween plays. It has no effect on a tween that repeats forever.
    void complete();
    void complete(const Completion& completion);

    // Stops the tween for good and emits `finished` with `false`, and a tween in a timeline leaves it. It runs the `cancel` callback unless the tween stands at the end that it completed at.
    void cancel();

    // Cancels the tween when it animates the target, or the tweens of a timeline that do. Returns whether the tween itself was cancelled.
    virtual bool cancelTarget(const Lifetime& target);

    [[nodiscard]] bool isPlaying() const noexcept {
        return !cancelled && !paused && !completed;
    }
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }
    [[nodiscard]] bool isReversed() const noexcept {
        return reversed;
    }
    [[nodiscard]] bool isCompleted() const noexcept {
        return completed;
    }
    [[nodiscard]] bool isActive() const noexcept {
        return !cancelled;
    }

    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // Returns how far the tween is through all its loops, or through the current loop when it repeats forever.
    [[nodiscard]] float getProgress() const noexcept;

    // Returns the length of one loop, which a speed-based tween only knows once it starts.
    [[nodiscard]] virtual float getDuration() const noexcept = 0;

    // Returns the length of all loops with the pauses between them, in the precision of the playhead, so the end of the tween is the exact end of its last loop. It is infinite for a tween that repeats forever.
    [[nodiscard]] double getTotalDuration() const noexcept;

    [[nodiscard]] Connection getConnection() {
        return Connection(std::weak_ptr<Connection::Link>(shared_from_this()));
    }

    // Cancels the tween, which is how a connection scope ends it. Blocking pauses it.
    void disconnect() override {
        cancel();
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return !cancelled;
    }
    void setBlocked(bool value) override {
        paused = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return paused;
    }

    // Emits `true` every time the tween completes and `false` when it is cancelled before completing, which is what waiting on a tween resumes on.
    Signal<bool> finished;

  protected:
    Tween() = default;

    // Resolves what the tween needs before its first render, such as the start values of its properties.
    virtual void prepare();

    // Renders the tween at a time inside one loop. The parameter `previous` is where the loop was before, and it lies outside the loop when the loop was just entered, so zero-length callbacks on its edges run. The parameter `loops` counts the completed loops of an incremental tween.
    virtual void renderLoop(float loopTime, float previous, int loops, bool silent) = 0;

    // Returns the progress to report to the `update` callback.
    [[nodiscard]] virtual float getRenderedProgress() const noexcept;

    // Ends the tweens that a timeline holds, those of a timeline that completed without their `cancel` callback.
    virtual void endChildren(bool timelineCompleted);

    // Drops the tween without running any callback and lets go of everything it holds, which is what shutdown needs before the Lua state closes.
    virtual void discard() noexcept;

    // Lets go of what only playing needs, once the tween ended for good.
    virtual void releasePlayback() noexcept;

    // Gives up the fields that a newer tween now animates on the same targets, cancelling whatever is left with nothing to animate.
    virtual void yieldTo(const PropertyTween& newer);

    [[nodiscard]] bool isInTimeline() const noexcept {
        return parent != nullptr;
    }
    [[nodiscard]] bool hasRendered() const noexcept {
        return rendered;
    }

  private:
    friend class Timeline;
    friend class TweenManager;
    friend class tweens::TweenObject;

    struct Position {
        int loop = 0;
        float time = 0.0F;
    };

    // A step across more loops than this reports the `loop` callbacks of its last loops only.
    static constexpr int kMaxLoopCalls = 256;

    static debug::ObjectCounter& counter;

    [[nodiscard]] Position locate(double totalTime) const noexcept;
    [[nodiscard]] float getLoopStart(int loop) const noexcept;
    [[nodiscard]] float getLoopEnd(int loop) const noexcept;

    // Moves the playhead to a time between 0 and the total duration and renders it. Timelines call it for the tweens they hold.
    void render(double totalTime, bool silent);

    // Advances a root tween by the elapsed time, spending the delay first.
    void advance(double seconds);

    // How a tween ends: `Completed` right after it reported its completion, `Removed` after it completed earlier or with a timeline that completed, and `Cancelled` before it completed.
    enum class Ending { Completed, Removed, Cancelled };

    void end(Ending ending);

    // Callers hold the callbacks while they run them, so a callback that cancels the tween keeps running while the tween lets go of them.
    std::shared_ptr<Callbacks> callbacks;
    std::function<ProcessMode()> parentMode;
    std::string tag;
    Lifetime owner;
    TweenManager* manager = nullptr;
    Timeline* parent = nullptr;
    std::size_t group = 0;
    double delay = 0.0;
    double delayLeft = 0.0;
    float repeatDelay = 0.0F;
    float timeScale = 1.0F;

    // The playhead counts in double precision, so a tween that repeats forever keeps exact steps however long it plays.
    double time = 0.0;
    int repeatCount = 0;
    tweens::LoopMode loopMode = tweens::LoopMode::Restart;
    ProcessMode processMode = ProcessMode::Inherit;
    MotionReduction motionReduction = MotionReduction::Keep;
    TimeSource timeSource = TimeSource::Scaled;
    bool autoRemove = true;
    bool paused = false;
    bool reversed = false;
    bool started = false;
    bool completed = false;
    bool cancelled = false;
    bool rendered = false;

    // Whether the manager advanced the tween before, and whether its next step counts no time, which `TweenManager::holdNew` asks of a tween that comes with work that took long.
    bool stepped = false;
    bool held = false;

    // Set until the playhead leaves the start moving forward, and again when it goes back to the start or seeks to it, so callbacks at time zero run every time the tween plays from its start.
    bool atStart = true;

    debug::TrackedObject tracked{counter};
};

} // namespace haylen::core
