#pragma once

#include "runtime/android/HandledMessages.hpp"

#include <android/native_window.h>
#include <game-activity/GameActivity.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <variant>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform::android {

// Carries what the UI thread of an Android activity hears, the activity that attaches, its lifecycle, its window and its input, and the holds of the engine and the work that begin on any thread, to the frame thread in the order it happened. The frame thread polls the descriptor of the queue, which wakes it when the queue fills, and the UI thread waits for the messages that the frame thread must handle before the callback of the activity returns, such as the end of the window. The queue grows when a slow frame lets it fill up, so no release of a key or a touch is ever dropped.
class MessageQueue final {
  public:
    enum class Signal : std::uint8_t {
        Resumed,
        Paused,
        FocusGained,
        FocusLost,
        // A hold of the engine began or ended.
        Held,
    };

    // The window of the activity, a new one or the one that changed its size, in pixels of the window.
    struct Window {
        ANativeWindow* window = nullptr;
        int width = 0;
        int height = 0;
    };

    // The end of the window of an activity.
    struct WindowDestroyed {
        ANativeWindow* window = nullptr;
    };

    // A new activity that shows the app that runs, and an activity that is destroyed.
    struct Attached {
        GameActivity* activity = nullptr;
    };

    // An activity that relaunches is destroyed only to be made again at once, such as for a new configuration or a new palette of the system.
    struct Detached {
        GameActivity* activity = nullptr;
        bool relaunching = false;
    };

    // Work that another thread hands the frame thread, such as a change of a display of a plugin.
    struct Task {
        std::function<void()> run;
    };

    // A motion event with the samples of its pointers that Android batched into it since the event before it, the oldest first, in the coordinates of the window.
    struct Motion {
        struct Sample {
            std::int64_t nanoseconds = 0;
            std::array<math::Vec2, Event::kMaxTouchPoints> positions{};
        };

        GameActivityMotionEvent event{};
        std::vector<Sample> samples{};
    };

    using Payload = std::variant<Signal, Window, WindowDestroyed, Attached, Detached, Task, Motion, GameActivityKeyEvent>;

    struct Message {
        std::uint64_t sequence = 0;
        Payload payload;
    };

    MessageQueue();
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;
    ~MessageQueue();

    // The descriptor that becomes readable when messages wait, which the looper of the frame thread polls.
    [[nodiscard]] int getDescriptor() const noexcept {
        return descriptor;
    }

    // Queues a message from any thread and returns its sequence, which `waitHandled` waits for.
    std::uint64_t push(Payload payload);

    // Quiets the descriptor that woke the frame thread, which then takes every waiting message.
    void quiet() noexcept;
    [[nodiscard]] bool pop(Message& message);

    // Whether a waiting message ends the window or the activity, whose callback holds the UI thread until the frame thread handles it.
    [[nodiscard]] bool isEnding();

    // Tells the threads that wait that the frame thread handled every message it popped.
    void markHandled() {
        handledMessages.markHandled();
    }

    void waitHandled(std::uint64_t sequence) {
        handledMessages.waitHandled(sequence);
    }

  private:
    static constexpr std::size_t kInitialCapacity = 64;

    void grow();

    std::mutex mutex;
    std::vector<Message> items;
    std::size_t head = 0;
    std::size_t count = 0;
    std::uint64_t pushed = 0;
    HandledMessages handledMessages;
    int descriptor = -1;
};

} // namespace haylen::platform::android
