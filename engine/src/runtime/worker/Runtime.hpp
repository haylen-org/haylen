#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Pen.hpp"
#include "platform/Touches.hpp"
#include "runtime/FrameTimer.hpp"
#include "runtime/Player.hpp"
#include "runtime/worker/Events.hpp"
#include "runtime/worker/Gamepads.hpp"
#include "runtime/worker/Window.hpp"

namespace haylen::platform::worker {

// Plays apps in a dedicated worker of the browser, the Worker mode of the web, which a page starts with `haylen-worker.js` so it can end the worker when the app stops answering. The runtime draws into the `OffscreenCanvas` that the page handed the worker, runs its frames on the animation frames of the worker and takes the input, the size of the canvas and the controllers that the page reads and posts. It calls the player as the window opens, draws its frames, receives its events and closes, as the platform layer of SDL does on the page.
class Runtime final {
  public:
    // The kinds of changes of the window that the page reports, in the order the page numbers them.
    enum class Change : std::uint8_t {
        FocusGained,
        FocusLost,
        MouseEnter,
        MouseLeave,
        Resized,
    };

    // Starts the frames of the command line, once the entry of the page started the process, and returns at once, while the animation frames of the worker keep running them. Returns 1 when the worker runs no animation frames or the player could not start.
    static int run(int argc, char** argv);

    // The runtime of the worker while its window lives.
    [[nodiscard]] static Runtime* find() noexcept;

    [[nodiscard]] Window& getWindow() noexcept {
        return window;
    }

    [[nodiscard]] Gamepads& getGamepads() noexcept {
        return gamepads;
    }

    // Ends the frames at the next animation frame, which closes the window and ends the player.
    void close() noexcept {
        closing = true;
    }

    // Paces the frames at the frames per second of the app, or at every animation frame for 0.
    void setFrameRate(int framesPerSecond);

    // Whether the movement of the mouse that the page posts is its raw movement, which the page tells as its lock changes and the moves then report as their raw delta.
    void setRawMotion(bool value) noexcept {
        rawMotion = value;
    }

    // What the page posts of the canvas and of itself, which reaches the runtime while its window lives and goes nowhere before or after. The pointers and the scroll come with their moment in milliseconds of the clock that the page and the worker share.
    static void receiveKey(std::string_view code, bool down, bool repeat, int modifiers);
    static void receiveMouse(Events::Mouse change, int button, math::Vec2 position, math::Vec2 movement, int modifiers, double moment);
    static void receiveTouch(std::uint64_t id, Touches::Phase phase, math::Vec2 position, int modifiers, const std::optional<Pen>& pen, double moment);
    static void receiveHover(Events::Hover change, math::Vec2 position, int modifiers, const Pen& pen, double moment);
    static void receiveScroll(math::Vec2 value, bool precise, int modifiers, double moment);
    static void receiveChange(Change change);

    // A hidden page stops the animation frames of its workers, so the frames run from timers while the page hides, at most at `kHiddenRate`, which keeps timers and network callbacks of the app going.
    static void setPageVisible(bool visible);

  private:
    static constexpr int kHiddenRate = 60;

    // The values that the page posts for each controller: its index, its buttons, the presses of each one and its axes.
    static constexpr std::size_t kRecordSize = 1 + 2 * Gamepads::kButtonCount + Gamepads::kAxisCount;
    static constexpr std::size_t kMaxControllers = 8;

    static void onFrame(void* state);
    [[nodiscard]] static bool hasAnimationFrames() noexcept;
    [[nodiscard]] static Player::Options getPlayerOptions();
    [[nodiscard]] static std::uint64_t toEngineTime(double moment) noexcept;

    [[nodiscard]] int initialize(int argc, char** argv);
    void frame();
    void start();
    [[nodiscard]] bool openWindow();
    void deliver(const Event& event);
    void readGamepads();
    void updateTiming();
    void quit() noexcept;

    Window window;
    Events events;
    Gamepads gamepads;
    FrameTimer timer;

    // The frames per second that the app asks for, or 0 for every refresh, which the timers of a hidden page follow while the frame driver of the process decides which frames play.
    int frameRate = 0;
    bool started = false;
    bool closing = false;
    bool hidden = false;
    bool rawMotion = false;

    // The controllers that the page posted last, with the revision of their ids, which the runtime reads again only when the page connected or lost one.
    std::vector<float> gamepadValues = std::vector<float>(kRecordSize * kMaxControllers);
    std::vector<std::string> gamepadIds;
    std::vector<Gamepads::Record> gamepadRecords;
    int gamepadRevision = -1;
};

} // namespace haylen::platform::worker
