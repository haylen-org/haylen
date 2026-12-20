#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace varn::runtime {
class Scheduler;
}

namespace varn::socket {
class TcpConnection;
}

namespace haylen::test {

// One connection that a `LoopbackServer` accepted. Its handler serves it from a thread of its own with calls that wait, while the connection runs on the event loop of the server. Every wait has a bound, so a client that stops answering ends the handler instead of holding it.
class LoopbackPeer final {
  public:
    static constexpr std::size_t kChunk = 64U * 1024U;
    static constexpr std::chrono::seconds kWait{30};

    LoopbackPeer(varn::runtime::Scheduler& eventLoop, std::shared_ptr<varn::socket::TcpConnection> accepted);

    LoopbackPeer(const LoopbackPeer&) = delete;
    LoopbackPeer& operator=(const LoopbackPeer&) = delete;

    // Reads at least one byte and at most the given count, or answers nothing once the client hung up, the connection failed or the wait ran out. A read of a few bytes leaves the rest that the client sent unread in the connection.
    [[nodiscard]] std::optional<std::string> read(std::size_t maxBytes = kChunk, std::chrono::milliseconds timeout = kWait);

    // Reads up to and with the delimiter, such as the blank line that ends the head of an HTTP request, and keeps what follows it for the next read.
    [[nodiscard]] std::optional<std::string> readUntil(std::string_view delimiter, std::chrono::milliseconds timeout = kWait);

    [[nodiscard]] std::optional<std::string> readExactly(std::size_t size, std::chrono::milliseconds timeout = kWait);

    // Writes the bytes and waits until the connection took them, and answers whether it did.
    bool write(std::string bytes);

    // Ends the sending side, so the client reads the end of the stream while it may still send.
    void shutdownSend();

    // Closes the connection. Closing it while bytes of the client wait unread resets the connection, as a server that crashes does.
    void close();

    // Whether the client hung up or the connection failed or closed.
    [[nodiscard]] bool hasEnded() const;

    // Runs the work on the event loop and waits until it reports its outcome, and answers that outcome, or false when it took longer than the bound.
    static bool runOnLoop(varn::runtime::Scheduler& eventLoop, std::function<void(std::function<void(bool)> done)> work);

  private:
    // What the handler and the callbacks of the event loop share, which outlives the peer while a callback still holds it.
    struct State {
        mutable std::mutex mutex;
        std::condition_variable changed;
        std::string buffer;
        bool receiving = false;
        bool ended = false;
    };

    // The outcome of work that the event loop ran for the handler.
    struct Outcome {
        std::mutex mutex;
        std::condition_variable settled;
        std::optional<bool> result;
    };

    // Asks the connection for more bytes unless a read already waits for them, and waits until bytes arrive, the connection ends or the deadline passes. It answers whether bytes arrived.
    bool fill(std::unique_lock<std::mutex>& lock, std::size_t maxBytes, std::chrono::steady_clock::time_point deadline);

    [[nodiscard]] std::string take(std::size_t size);

    varn::runtime::Scheduler& scheduler;
    std::shared_ptr<varn::socket::TcpConnection> connection;
    std::shared_ptr<State> state = std::make_shared<State>();
};

} // namespace haylen::test
