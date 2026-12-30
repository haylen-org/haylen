#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>

namespace haylen::gpu::metal {

// The compiles that run on the threads of Metal, a few at a time and the others in the order they came. Metal hands every compile to one service of the system, which holds the memory of all that run at once and ends when a device has too little of it, so a view that asks for a hundred pipelines in one frame never starts them all together. A pipeline that goes takes its compile along unless that runs already, and a device that ends starts none of those that still wait and waits for none that runs. A compile that the service refused may go behind the others and run again, since the service itself fails now and then, such as when the system ends it for its memory, and starts anew for the next compile. Every method may run on any thread.
class BackgroundCompiles final : public std::enable_shared_from_this<BackgroundCompiles> {
  public:
    // Whether a compile ended for good or waits behind the others to run again.
    enum class Outcome : std::uint8_t {
        Done,
        Again,
    };

    // The times that a compile runs at most, after which its last failure is the answer.
    static constexpr int kMostAttempts = 3;

    // A compile, which gets the number of its attempt from 1 on and calls what it gets once Metal is done with it. The attempt `kMostAttempts` never runs again, whatever it answers.
    using Compile = std::function<void(int attempt, std::function<void(Outcome)> ended)>;

    // The compiles that run together on a device with the memory in bytes, whose service runs as many at once as `places` says. A compile beyond the places gains nothing, and a pipeline that a frame makes in place would wait behind it. The service may hold only some dozens of megabytes on a device with little memory, which one large program of a surface takes alone.
    [[nodiscard]] static constexpr std::size_t countAtOnce(std::uint64_t memory, std::size_t places) noexcept {
        return memory <= kSmallMemory ? 1 : std::clamp<std::size_t>(places, 1, kMostAtOnce);
    }

    explicit BackgroundCompiles(std::size_t together) noexcept : atOnce(together) {}
    BackgroundCompiles(const BackgroundCompiles&) = delete;
    BackgroundCompiles& operator=(const BackgroundCompiles&) = delete;

    // Starts the compile of a pipeline, by its number, or lets it wait for one that ends. Nothing starts once the compiles closed.
    void start(std::uint64_t pipeline, Compile compile);

    // Lets go of the compile of a pipeline that did not start yet.
    void drop(std::uint64_t pipeline) noexcept;
    void close() noexcept;

  private:
    static constexpr std::size_t kMostAtOnce = 4;
    // Devices sold with 2 GB report a little less.
    static constexpr std::uint64_t kSmallMemory = 2ULL << 30U;

    struct Waiting {
        std::uint64_t pipeline = 0;
        Compile compile;
        int attempt = 1;
    };

    void add(Waiting next);

    // Starts the next compiles while fewer than `atOnce` run.
    void runNext();

    const std::size_t atOnce;
    std::mutex mutex;
    std::deque<Waiting> waiting;
    std::size_t running = 0;
    bool closed = false;
};

} // namespace haylen::gpu::metal
