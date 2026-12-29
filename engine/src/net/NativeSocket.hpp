#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include "haylen/net/Socket.hpp"
#include "net/SocketTransport.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace varn::socket {
class ConnectAttempt;
class TcpConnection;
} // namespace varn::socket

namespace haylen::net {

// Runs a TCP socket on the event loop of the scheduler, with TLS when its options ask for it, which connects in the background and reports on the thread that polls the loop.
class NativeSocket final : public SocketTransport {
  public:
    NativeSocket(varn::runtime::Scheduler& scheduler, const std::string& host, int port, const Socket::Options& options, Sink sink);
    ~NativeSocket() override;

    NativeSocket(const NativeSocket&) = delete;
    NativeSocket& operator=(const NativeSocket&) = delete;

    void send(std::string bytes) override;
    void shutdownSend() override;
    void close() override;
    void resume() override;
    void flush() override;
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept override;

  private:
    // What the transport and the callbacks of its connection share. The callbacks hold it, so they never touch the transport, which its socket may destroy at any time, and once the connection finished they report nothing.
    struct Link {
        Sink sink;
        std::shared_ptr<varn::socket::ConnectAttempt> attempt{};
        std::shared_ptr<varn::socket::TcpConnection> socket{};
        std::size_t waiting = 0;
        std::size_t held = 0;
        bool paused = false;
        bool remoteEnded = false;
        bool localEnded = false;
        bool finished = false;
    };

    static constexpr int kReadSize = 64 * 1024;

    // The bytes that arrived and wait for the owner of the sink at most, past which the socket reads no more, so the network holds the server back.
    static constexpr std::size_t kMaxHeldBytes = 4U * 1024U * 1024U;

    // The bound of the bytes that wait to be written, which only an app that sends far faster than its connection carries reaches.
    static constexpr std::size_t kMaxQueuedBytes = 1024U * 1024U * 1024U;

    static void receive(const std::shared_ptr<Link>& target);
    static void fail(Link& target, const std::string& reason, Failure::Code code = Failure::Code::Failed);
    static void finish(Link& target);

    std::shared_ptr<Link> link;
};

} // namespace haylen::net
