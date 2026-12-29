#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "haylen/net/Failure.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/platform/SocketsClient.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace haylen::net {

// The platform side of a TCP socket. Destroying it ends the connection without reporting anything more.
class SocketTransport {
  public:
    struct Event {
        enum class Kind : std::uint8_t {
            Opened,
            Received,
            Ended,
            Failed,
            Closed,
        };

        Kind kind = Kind::Opened;

        // The bytes that arrived, or the sentence of a failure, whose code says why.
        std::string data{};
        Failure::Code failure = Failure::Code::Failed;
    };

    // Receives the events of the transport on the thread that polls the event loop. A transport reports a failure before its closed event, and nothing after it.
    using Sink = std::function<void(Event)>;

    virtual ~SocketTransport() = default;

    virtual void send(std::string bytes) = 0;
    virtual void shutdownSend() = 0;

    // Ends the connection at once, which then reports its closed event.
    virtual void close() = 0;

    // The owner of the sink took everything that was reported, so a transport that stopped reading once too much waited reads on.
    virtual void resume() {}

    // Writes now what waits, as far as the system takes it. A transport that writes by itself, such as the one of a page, has nothing to do.
    virtual void flush() {}

    // The bytes sent that still wait to be written to the network.
    [[nodiscard]] virtual std::size_t getBufferedAmount() const noexcept = 0;

    // Opens the transport of the platform: the service `haylen.platform.Sockets` where the platform provides one, such as a console, and otherwise a socket of the event loop of the scheduler.
    [[nodiscard]] static std::unique_ptr<SocketTransport> open(varn::runtime::Scheduler& scheduler, platform::SocketsClient service, const std::string& host, int port, const Socket::Options& options, Sink sink);
};

} // namespace haylen::net
