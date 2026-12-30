#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "net/WebSocketProtocol.hpp"
#include "net/WebSocketTransport.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace varn::socket {
class ConnectAttempt;
class TcpConnection;
} // namespace varn::socket

namespace haylen::net {

// Runs a WebSocket on a socket of the event loop of the engine, so its connection, TLS handshake, upgrade and frames all run on the thread that polls that loop and report to the sink there. Destroying it ends the connection without reporting anything more, after one close frame that waits for nothing.
class NativeWebSocket final : public WebSocketTransport {
  public:
    NativeWebSocket(varn::runtime::Scheduler& scheduler, const std::string& url, std::vector<std::string> protocols, std::size_t maxMessageSize, float connectTimeout, Sink sink);
    ~NativeWebSocket() override;

    NativeWebSocket(const NativeWebSocket&) = delete;
    NativeWebSocket& operator=(const NativeWebSocket&) = delete;

    void send(std::string data, bool binary) override;
    void ping(std::string payload) override;
    void close(int code, std::string reason) override;
    void abandon() override;
    void resume() override;
    void flush() override;
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept override;

  private:
    // What the transport and the callbacks of its socket share. The callbacks hold it, so they never touch the transport, which the app may destroy at any time, and once the transport stopped they report nothing.
    struct Connection {
        varn::runtime::Scheduler& scheduler;
        std::string url{};
        WebSocketProtocol::Address address{};
        std::vector<std::string> protocols{};
        std::size_t maxMessageSize = 0;
        std::string key{};
        Sink sink{};
        std::shared_ptr<varn::socket::ConnectAttempt> attempt{};
        std::shared_ptr<varn::socket::TcpConnection> socket{};
        std::string incoming{};
        std::string message{};
        bool messageBinary = false;
        bool messageStarted = false;
        std::size_t buffered = 0;
        std::size_t held = 0;
        bool paused = false;
        bool opened = false;
        bool closing = false;
        bool finished = false;
        bool stopped = false;
    };

    // The bound of the bytes that wait to be written, which only an app that sends far faster than its connection carries reaches.
    static constexpr std::size_t kMaxQueuedBytes = 1024U * 1024U * 1024U;
    static constexpr int kReadSize = 64 * 1024;

    // The bytes that arrived and wait for the owner of the sink at most, past which the socket reads no more, so the network holds the server back.
    static constexpr std::size_t kMaxHeldBytes = 4U * 1024U * 1024U;
    static constexpr long long kCloseTimeoutMs = 5000;

    static void start(const std::shared_ptr<Connection>& target, float connectTimeout);
    static void receive(const std::shared_ptr<Connection>& target);
    static void readHead(const std::shared_ptr<Connection>& target);
    static void readFrames(const std::shared_ptr<Connection>& target);
    static void handleFrame(const std::shared_ptr<Connection>& target, WebSocketProtocol::Frame frame);
    static void handleClose(const std::shared_ptr<Connection>& target, const std::string& payload);
    static void write(const std::shared_ptr<Connection>& target, std::string frame, std::size_t counted);
    static void report(Connection& target, Event event);
    static void fail(const std::shared_ptr<Connection>& target, const std::string& reason, Failure::Code code = Failure::Code::Failed);
    static void refuse(const std::shared_ptr<Connection>& target, int code, const std::string& reason);
    static void finish(const std::shared_ptr<Connection>& target, int code, std::string reason);
    static void hangUp(const std::shared_ptr<Connection>& target);
    static void hangUpAfter(const std::shared_ptr<Connection>& target, std::string frame);

    std::shared_ptr<Connection> connection;
};

} // namespace haylen::net
