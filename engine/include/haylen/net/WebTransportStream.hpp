#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/core/Signal.hpp"

namespace haylen::net {

class WebTransport;

// One stream of a `WebTransport`, whose bytes arrive once and in order, without waiting for those of any other stream. Either side opens it: both sides write on a bidirectional one, and only the side that opened it writes on the others. The bytes come in pieces of any size, whatever the pieces the other side wrote, so the app or its protocol finds its messages in them. The signals fire while the transport pumps, and the stream drops its listeners once both of its directions ended or its transport closed.
class WebTransportStream final {
  public:
    WebTransportStream(std::weak_ptr<WebTransport> owner, std::int64_t value, bool twoWay, bool remote) noexcept;

    WebTransportStream(const WebTransportStream&) = delete;
    WebTransportStream& operator=(const WebTransportStream&) = delete;

    // Writes the bytes after those before them. Throws `std::logic_error` for a stream that this side only reads and a failure of the code `notOpen` for one that it finished or gave up, or whose transport is not open, while the bytes for a stream that the server stopped are dropped.
    void write(std::span<const std::byte> data);

    // Ends the writing of this side once the bytes before it left, so the server reads the end of the stream. A stream whose writing already ended, or whose transport closed, stays as it is.
    void finish();

    // Gives up both directions at once with an application error code, which the server hears. The bytes that wait are dropped, and the stream reports nothing more. A stream whose transport closed stays as it is.
    void reset(std::uint32_t code = 0);

    // The ID that the platform gave the stream, which no other stream of its transport has.
    [[nodiscard]] std::int64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] bool isBidirectional() const noexcept {
        return bidirectional;
    }

    // Whether the server may still write on the stream, and whether this side may.
    [[nodiscard]] bool isReadable() const noexcept {
        return readable;
    }
    [[nodiscard]] bool isWritable() const noexcept {
        return writable;
    }

    core::Signal<std::span<const std::byte>> received;

    // Fires once the server ended its writing and all of its bytes arrived.
    core::Signal<> finished;

    // Fires with the application error code when the server gives up its writing, so the bytes that did not arrive yet never do.
    core::Signal<std::uint32_t> aborted;

    // Fires with the application error code when the server reads the stream no longer, so what this side writes from then on is dropped.
    core::Signal<std::uint32_t> stopped;

  private:
    friend class WebTransport;

    // Why this side writes no more.
    enum class Writing : std::uint8_t {
        Open,
        ReadOnly,
        Finished,
        Reset,
        Stopped,
    };

    [[nodiscard]] std::shared_ptr<WebTransport> findOpenTransport() const;
    void endWriting(Writing reason) noexcept;

    // Drops the listeners of a stream whose directions ended or whose transport closed.
    void end() noexcept;

    std::weak_ptr<WebTransport> transport;
    std::int64_t id;
    bool bidirectional;
    bool readable;
    bool writable;
    Writing writing;
};

} // namespace haylen::net
