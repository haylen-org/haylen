#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/net/Failure.hpp"
#include "haylen/platform/WebSocketsClient.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace haylen::net {

// The platform side of a WebSocket. Destroying it ends the connection without reporting anything more.
class WebSocketTransport {
  public:
    struct Event {
        enum class Kind : std::uint8_t {
            Opened,
            Received,
            Ponged,
            Closed,
            Failed,
        };

        Kind kind = Kind::Opened;
        std::string text{};
        bool binary = false;
        int code = 0;
        Failure::Code failure = Failure::Code::Failed;
    };

    // Receives transport events from any thread. A transport reports a failure before its closed event, and nothing after it.
    using Sink = std::function<void(Event)>;

    virtual ~WebSocketTransport() = default;

    virtual void send(std::string data, bool binary) = 0;
    virtual void ping(std::string payload) = 0;
    virtual void close(int code, std::string reason) = 0;

    // Ends a connection whose other side fell silent, without a goodbye. The network may still deliver one much later, and a server would take it for a client that left on purpose and give its place away. A transport that finds a silent connection by itself, such as the one of a page, has nothing to do.
    virtual void abandon() {}

    // The owner of the sink took everything that was reported, so a transport that stopped reading once too much waited reads on.
    virtual void resume() {}

    // Writes now what waits, as far as the system takes it. A transport that writes by itself, such as the one of a page, has nothing to do.
    virtual void flush() {}

    // The bytes of messages that were sent and still wait to be written to the network.
    [[nodiscard]] virtual std::size_t getBufferedAmount() const noexcept = 0;

    // Opens the transport of the platform: the service `haylen.platform.WebSockets` where the platform provides one, such as the WebSocket of the page in the browser, which applies its own limits and leaves the timeout to the socket, and otherwise a socket of the event loop of the scheduler, which refuses messages larger than the maximum size and gives up on a connection that has not opened within the connect timeout in seconds.
    [[nodiscard]] static std::unique_ptr<WebSocketTransport> open(varn::runtime::Scheduler& scheduler, platform::WebSocketsClient service, const std::string& url, const std::vector<std::string>& protocols, std::size_t maxMessageSize, float connectTimeout, Sink sink);
};

} // namespace haylen::net
