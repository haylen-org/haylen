#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>

namespace haylen::audio {

// The thread on which a device opens, starts, stops and closes its outputs, one call after another, since each of them waits for the system, such as for the last period of the sound or for the audio service. So no frame waits for them, and no output opens before the one ahead of it closed. A platform without threads besides the one of the frames, such as a page, runs each call at once, where none of them blocks.
class OutputThread final {
  public:
    OutputThread() = default;

    // Ends the thread after the calls that it still has, whose captures live as long as it does.
    ~OutputThread();

    OutputThread(const OutputThread&) = delete;
    OutputThread& operator=(const OutputThread&) = delete;

    // Runs the call after the ones before it. A call never throws.
    void post(std::function<void()> call);

    // Waits until every call ran, for the bound at most, and tells whether they did.
    [[nodiscard]] bool finish(std::chrono::steady_clock::duration bound);

  private:
    struct State {
        std::mutex mutex;
        std::condition_variable changed;
        std::deque<std::function<void()>> calls;
        bool running = false;
        bool ended = false;
    };

    static void run(State& state);

    // The calls that wait, which the thread shares, so a system that never answers holds the thread alone. Nothing until the first call starts the thread.
    std::shared_ptr<State> state;
};

} // namespace haylen::audio
