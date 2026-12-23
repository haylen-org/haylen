#pragma once

#include <atomic>
#include <memory>
#include <thread>

namespace haylen::platform::server {

// The signals that ask the dedicated server to stop, SIGINT and SIGTERM on POSIX and the events of the console on Windows, which it counts so its ticks answer them: the first one lets the app end its matches and the second one stops the server at once. The runtime of the server keeps it as a capability, which the handler of the console of Windows reaches through the process.
class StopSignals final {
  public:
    StopSignals() = default;
    ~StopSignals();

    StopSignals(const StopSignals&) = delete;
    StopSignals& operator=(const StopSignals&) = delete;
    StopSignals(StopSignals&&) = delete;
    StopSignals& operator=(StopSignals&&) = delete;

    // Takes the stop signals of the process from now on. Call it on the main thread once the process exists and before the engine starts a thread, since POSIX hands a signal to any thread that does not block it.
    void listen();

    [[nodiscard]] int getCount() const noexcept {
        return count.load(std::memory_order_acquire);
    }

    // Counts a stop signal, on the thread that received it.
    void receive() noexcept {
        count.fetch_add(1, std::memory_order_acq_rel);
    }

  private:
    // Waits for the signals on a thread of its own on POSIX, which ends once the server stops.
    void wait();

    // Hands an event of the console of Windows to the stop signals of the process, and answers whether it took it.
    static int handleConsole(unsigned long type) noexcept;

    std::atomic<int> count = 0;
    // Whether the server ended, which the handler of a console that closes waits for on a thread of the system, so it lives as long as that thread needs it.
    std::shared_ptr<std::atomic<bool>> ending = std::make_shared<std::atomic<bool>>(false);
    std::thread waiter;
    bool listening = false;
};

} // namespace haylen::platform::server
