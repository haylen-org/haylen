#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "support/LoopbackPeer.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace varn::socket {
class TcpListener;
}

namespace haylen::test {

// A TCP server on 127.0.0.1 for the tests of the network, which runs on an event loop of Varn on a thread of its own, so the client under test and the server never share a loop. Each connection it accepts goes to the handler on a thread of its own, which serves it through the waiting calls of `LoopbackPeer`, and the connection closes once the handler returns. The server closes every connection when it goes and waits for its handlers.
class LoopbackServer final {
  public:
    using Handler = std::function<void(LoopbackPeer& peer)>;

    // The refused ports lie below the first port that any system hands to a bind to port 0, which is 32768 on Linux and Android and 49152 on the others, so no server of a test that runs beside it, in this process or another, takes the port and answers.
    static constexpr int kFirstRefusedPort = 20000;
    static constexpr int kFirstEphemeralPort = 32768;

    // Throws `std::runtime_error` when the server cannot listen.
    explicit LoopbackServer(Handler connectionHandler);
    ~LoopbackServer();

    LoopbackServer(const LoopbackServer&) = delete;
    LoopbackServer& operator=(const LoopbackServer&) = delete;

    [[nodiscard]] int getPort() const noexcept {
        return port;
    }

    // The address of the server with the scheme, such as `ws`, and the path.
    [[nodiscard]] std::string getUrl(std::string_view scheme, std::string_view path = "/") const;

    // A port of 127.0.0.1 that nothing listens on, so every connection to it is refused at once, which it finds by listening on each port in turn for a moment. It throws `std::runtime_error` when every port of its range is taken.
    [[nodiscard]] static int findRefusedPort();

  private:
    static constexpr std::chrono::milliseconds kPollBudget{10};
    static constexpr std::chrono::seconds kListenWait{10};

    void runLoop();
    void acceptNext();
    void serve(const std::shared_ptr<LoopbackPeer>& peer);

    Handler handler;
    std::unique_ptr<varn::runtime::Scheduler> scheduler;
    std::shared_ptr<varn::socket::TcpListener> listener;
    std::atomic<bool> stopping = false;
    int port = 0;
    std::mutex mutex;
    std::vector<std::shared_ptr<LoopbackPeer>> peers;
    std::vector<std::thread> handlers;

    // Declared last, so it starts once everything it runs exists.
    std::thread loopThread;
};

} // namespace haylen::test
