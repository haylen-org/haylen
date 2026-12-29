#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebTransportStream.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::core {
class FailureList;
}

namespace haylen::net {

// One WebTransport session with a server of any protocol, such as a game server that a plugin speaks to, with every stream and datagram of the session in the hands of the app, while `WebTransportSession` carries the peer of a match over the same connections. It connects through the service `haylen.platform.WebTransports` in the background, and its signals fire on the thread that pumps it. After the closed signal it drops its listeners and those of its streams.
class WebTransport final : public std::enable_shared_from_this<WebTransport> {
  public:
    enum class State : std::uint8_t {
        Connecting,
        Open,
        Closing,
        Closed,
    };

    // A header of the request that opens the session.
    struct Header {
        std::string name;
        std::string value;
    };

    // The seconds of silence after which either side of a connection ends it, and the seconds of silence after which it asks the other side for a sign of life unless the options say otherwise.
    static constexpr float kIdleTimeout = 30.0F;
    static constexpr float kDefaultKeepAlive = 10.0F;

    // A stream that both sides write on, or one that this side alone writes on.
    struct StreamOptions {
        bool bidirectional = true;
    };

    struct Options {
        // The headers that the request carries besides its own, such as an authorization, whose names are lowercase on the wire. The page of a browser sends none.
        std::vector<Header> headers{};
        // The SHA-256 hashes in hexadecimal of the certificates that the connection trusts without a certificate authority, such as the one of a server for development.
        std::vector<std::string> serverCertificateHashes{};
        // The seconds of silence after which the connection asks the server for a sign of life, so a session in which nobody has anything to say lasts, or 0 to never ask. The browser of a page decides this alone.
        float keepAlive = kDefaultKeepAlive;
    };

    static constexpr std::size_t kMaxReasonSize = 1024;

    // Throws `core::ContractError` with `unsupported` on a platform without a WebTransport client and for headers on one that sends none, and `std::invalid_argument` for an address that does not start with `https://`, a hash that is not 64 hexadecimal digits, a header that HTTP/3 does not carry and a keep-alive that does not come before the idle timeout.
    [[nodiscard]] static std::shared_ptr<WebTransport> connect(platform::WebTransportsClient service, std::string address, Options settings);

    // Throws `std::invalid_argument` for an address that does not start with `https://` and for a hash that is not 64 hexadecimal digits.
    static void checkAddress(std::string_view address, std::span<const std::string> serverCertificateHashes);

    // Throws `std::invalid_argument` for a keep-alive in seconds that is neither 0 nor a time below the idle timeout.
    static void checkKeepAlive(float seconds);

    WebTransport(const WebTransport&) = delete;
    WebTransport& operator=(const WebTransport&) = delete;
    ~WebTransport();

    // Opens a stream, which takes bytes at once. Throws a failure of the code `notOpen` while the session is not open and of the code `busy` while the server allows no more streams.
    [[nodiscard]] std::shared_ptr<WebTransportStream> openStream(const StreamOptions& options);

    // Sends one datagram, which arrives whole at most once, in any order, or never. Throws a failure of the code `notOpen` while the session is not open and of the code `tooLarge` for more bytes than `getMaxDatagramSize` answers.
    void sendDatagram(std::span<const std::byte> data);

    // Closes the session with an application error code and a reason of at most 1024 bytes, which the server hears and the closed signal reports at the next pump. What waited to be sent on its streams may not leave.
    void close(std::uint32_t code = 0, std::string_view reason = {});

    // Delivers what happened since the last call, and returns whether it delivered anything. A listener that fails keeps no other listener and no other event from its turn, and its failure is thrown once they all had it.
    bool pump();

    // Lets go of the session at once, which the owner of the platform services does before they end, such as an engine that stops. The transport reports nothing after.
    void detach() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }
    [[nodiscard]] const std::string& getUrl() const noexcept {
        return url;
    }

    // The most bytes of one datagram, or 0 before the session opened.
    [[nodiscard]] std::uint32_t getMaxDatagramSize() const noexcept {
        return maxDatagramSize;
    }

    // The seconds of the last round trip that the platform measured, or none before the first.
    [[nodiscard]] std::optional<double> getRoundTrip() const noexcept {
        return roundTrip;
    }

    // The bytes written on the streams that still waited to be written to the network at the last pump, which an app that sends a lot watches to send no faster than the connection carries.
    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return bufferedAmount;
    }

    core::Signal<> opened;

    // Fires with every stream that the server opens. Its bytes come after it, so a listener that connects to the stream here misses none.
    core::Signal<const std::shared_ptr<WebTransportStream>&> streamOpened;
    core::Signal<std::span<const std::byte>> datagramReceived;

    // Fires with a sentence when the session fails, before the closed signal.
    core::Signal<const Failure&> failed;

    // Fires once when the session ended, with the application error code and the reason of the side that closed it.
    core::Signal<std::uint32_t, std::string_view> closed;

  private:
    friend class WebTransportStream;

    // An event of the platform that waits for the next pump, whose bytes or text sit in the arena of its list.
    struct Entry {
        platform::WebTransportsClient::EventKind kind{};
        std::int64_t stream = 0;
        bool bidirectional = false;
        Failure::Code failure = Failure::Code::Failed;
        std::uint32_t closeCode = 0;
        std::uint32_t maxDatagramSize = 0;
        double roundTrip = 0.0;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    struct Entries {
        std::vector<Entry> events;
        std::vector<std::byte> bytes;

        void add(Entry entry, std::span<const std::byte> data);
        void clear() noexcept;
    };

    explicit WebTransport(std::string address) noexcept;

    static void checkHeader(const Header& header);

    void open(const platform::WebTransportsClient& service, const Options& settings);
    void checkOpen() const;
    void hear(const platform::WebTransportsClient::Event& event);
    void deliver(const Entry& event, std::span<const std::byte> data, core::FailureList& failures);
    void deliverStream(const Entry& event, std::span<const std::byte> data, core::FailureList& failures);
    void end(std::uint32_t code, std::string_view reason, core::FailureList& failures);
    void release() noexcept;
    void removeEnded(WebTransportStream& stream);
    void dropListeners() noexcept;

    std::string url;
    platform::WebTransportConnectionClient connection;
    bool connected = false;
    State state = State::Connecting;
    std::uint32_t maxDatagramSize = 0;
    std::optional<double> roundTrip;
    std::uint64_t bufferedAmount = 0;
    std::map<std::int64_t, std::shared_ptr<WebTransportStream>> streams;
    Entries waiting;
    Entries reading;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebTransport::State> : EnumTable<haylen::net::WebTransport::State> {
    static constexpr std::array<Entry, 4> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closing", Value::Closing}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
