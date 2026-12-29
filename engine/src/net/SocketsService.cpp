#include "net/SocketsService.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "haylen/net/Failure.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/SocketProvider.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/UdpSocketProvider.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketProvider.hpp"
#include "net/ContractArguments.hpp"

namespace haylen::net {

template <typename Event> void SocketsService::report(const Listener& listener, const Event& event) {
    if (const std::shared_ptr<const core::ContractCallback> held = listener.lock()) {
        held->invoke(Event::toC(event).header);
    }
}

// What every socket of a plugin shares: the callback that its events reach, which goes with the object.
class SocketsService::Held {
  public:
    Held(SocketsService& owner, core::ContractCallback callback) : service(owner), events(std::make_shared<const core::ContractCallback>(std::move(callback))) {}
    virtual ~Held() = default;

    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;

  protected:
    [[nodiscard]] static std::span<const std::uint8_t> toUnsigned(std::span<const std::byte> bytes) noexcept {
        return {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()};
    }

    SocketsService& service;
    std::shared_ptr<const core::ContractCallback> events;
};

class SocketsService::HeldWebSocket final : public Held, public WebSocketProvider {
  public:
    using Event = WebSocketClient::Event;
    using Kind = WebSocketClient::EventKind;

    // The socket outlives its listeners, so they read its subprotocol through the reference.
    HeldWebSocket(SocketsService& owner, core::ContractCallback callback, std::shared_ptr<WebSocket> value) : Held(owner, std::move(callback)), socket(std::move(value)) {
        const Listener listener = events;
        // clang-format off
        socket->opened.connect([listener, &opened = *socket] {
            report(listener, Event{.kind = Kind::Opened, .text = opened.getProtocol()});
        });
        socket->received.connect([listener](std::string_view data, bool binary) {
            const auto message = binary ? WebSocketClient::MessageKind::Binary : WebSocketClient::MessageKind::Text;
            report(listener, Event{.kind = Kind::Received, .data = std::as_bytes(std::span(data)), .message = message});
        });
        socket->failed.connect([listener](const Failure& failure) {
            report(listener, Event{.kind = Kind::Failed, .failure = failure.code, .text = failure.message});
        });
        socket->ponged.connect([listener](std::string_view payload) {
            report(listener, Event{.kind = Kind::Ponged, .data = std::as_bytes(std::span(payload))});
        });
        socket->disconnected.connect([listener](int status, std::string_view reason) {
            report(listener, Event{.kind = Kind::Disconnected, .code = status, .text = reason});
        });
        socket->reconnecting.connect([listener](int attempt, float delay) {
            report(listener, Event{.kind = Kind::Reconnecting, .attempt = attempt, .delay = delay});
        });
        socket->closed.connect([listener](int status, std::string_view reason) {
            report(listener, Event{.kind = Kind::Closed, .code = status, .text = reason});
        });
        // clang-format on
    }

    [[nodiscard]] WebSocketClient::State getState() noexcept override {
        return ContractArguments::toEnum<WebSocketClient::State>(socket->getState());
    }
    void send(std::span<const std::byte> data, WebSocketClient::MessageKind kind) override {
        if (kind == WebSocketClient::MessageKind::Text) {
            socket->send(std::string_view(reinterpret_cast<const char*>(data.data()), data.size()));
        } else {
            socket->sendBinary(toUnsigned(data));
        }
    }
    void ping(std::span<const std::byte> payload) override {
        socket->ping(std::string_view(reinterpret_cast<const char*>(payload.data()), payload.size()));
    }
    [[nodiscard]] double getRoundTrip() noexcept override {
        return socket->getRoundTrip().value_or(kNoRoundTrip);
    }
    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        return socket->getBufferedAmount();
    }
    void close(std::int32_t status, std::string_view reason) override {
        ContractArguments::checked([&] { socket->close(status == 0 ? kNormalClosure : status, reason); });
    }

    // Releasing the object destroys it, and the socket goes on in the plugin of the network until the server ended the connection.
    void release() noexcept override {
        socket->close();
        service.release(*this);
    }

  private:
    static constexpr double kNoRoundTrip = -1.0;
    static constexpr int kNormalClosure = 1000;

    std::shared_ptr<WebSocket> socket;
};

class SocketsService::HeldSocket final : public Held, public SocketProvider {
  public:
    using Event = SocketClient::Event;
    using Kind = SocketClient::EventKind;

    HeldSocket(SocketsService& owner, core::ContractCallback callback, std::shared_ptr<Socket> value) : Held(owner, std::move(callback)), socket(std::move(value)) {
        const Listener listener = events;
        // clang-format off
        socket->opened.connect([listener] {
            report(listener, Event{.kind = Kind::Opened});
        });
        socket->received.connect([listener](std::span<const std::uint8_t> bytes) {
            report(listener, Event{.kind = Kind::Received, .data = std::as_bytes(bytes)});
        });
        socket->ended.connect([listener] {
            report(listener, Event{.kind = Kind::Ended});
        });
        socket->failed.connect([listener](std::string_view message) {
            report(listener, Event{.kind = Kind::Failed, .text = message});
        });
        socket->closed.connect([listener] {
            report(listener, Event{.kind = Kind::Closed});
        });
        // clang-format on
    }

    [[nodiscard]] SocketClient::State getState() noexcept override {
        return ContractArguments::toEnum<SocketClient::State>(socket->getState());
    }
    void send(std::span<const std::byte> data) override {
        socket->send(toUnsigned(data));
    }
    void shutdownSend() override {
        socket->shutdownSend();
    }
    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        return socket->getBufferedAmount();
    }
    void close() noexcept override {
        socket->close();
    }
    void release() noexcept override {
        socket->close();
        service.release(*this);
    }

  private:
    std::shared_ptr<Socket> socket;
};

class SocketsService::HeldUdpSocket final : public Held, public UdpSocketProvider {
  public:
    using Event = UdpSocketClient::Event;
    using Kind = UdpSocketClient::EventKind;

    HeldUdpSocket(SocketsService& owner, core::ContractCallback callback, std::shared_ptr<UdpSocket> value) : Held(owner, std::move(callback)), socket(std::move(value)) {
        const Listener listener = events;
        // clang-format off
        socket->opened.connect([listener] {
            report(listener, Event{.kind = Kind::Opened});
        });
        socket->received.connect([listener](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
            report(listener, Event{.kind = Kind::Received, .data = std::as_bytes(bytes), .host = host, .port = static_cast<std::uint32_t>(port)});
        });
        socket->failed.connect([listener](std::string_view message) {
            report(listener, Event{.kind = Kind::Failed, .text = message});
        });
        socket->closed.connect([listener] {
            report(listener, Event{.kind = Kind::Closed});
        });
        // clang-format on
    }

    [[nodiscard]] UdpSocketClient::State getState() noexcept override {
        return ContractArguments::toEnum<UdpSocketClient::State>(socket->getState());
    }
    [[nodiscard]] std::uint32_t getPort() noexcept override {
        return static_cast<std::uint32_t>(socket->getPort());
    }
    void send(std::string_view host, std::uint32_t port, std::span<const std::byte> data) override {
        ContractArguments::checked([&] { socket->send(host, ContractArguments::readPort(port), toUnsigned(data)); });
    }
    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        return socket->getBufferedAmount();
    }
    void close() noexcept override {
        socket->close();
    }
    void release() noexcept override {
        socket->close();
        service.release(*this);
    }

  private:
    std::shared_ptr<UdpSocket> socket;
};

SocketsService::SocketsService(NetPlugin& owner) noexcept : plugin(owner) {}

SocketsService::~SocketsService() = default;

void SocketsService::stop() noexcept {
    sockets.clear();
}

WebSocketClient SocketsService::connectWebSocket(std::string_view url, const SocketsClient::WebSocketOptions& options, HaylenCallback events) {
    core::ContractCallback callback(events);
    WebSocket::Options settings{.protocols = ContractArguments::readTexts(options.protocols)};
    ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
    ContractArguments::set(settings.connectTimeout, options.connectTimeout);
    settings.reconnect.enabled = options.reconnect.enabled;
    settings.reconnect.maxAttempts = options.reconnect.maxAttempts;
    ContractArguments::set(settings.reconnect.initialDelay, options.reconnect.initialDelay);
    ContractArguments::set(settings.reconnect.maxDelay, options.reconnect.maxDelay);
    ContractArguments::set(settings.reconnect.multiplier, options.reconnect.multiplier);
    ContractArguments::set(settings.reconnect.jitter, options.reconnect.jitter);
    settings.reconnect.jitter = std::max(settings.reconnect.jitter, 0.0F);

    std::shared_ptr<WebSocket> socket = ContractArguments::checked([&] { return plugin.connectWebSocket(std::string(url), std::move(settings)); });
    auto held = std::make_unique<HeldWebSocket>(*this, std::move(callback), std::move(socket));
    const WebSocketClient client = held->getClient();
    sockets.push_back(std::move(held));
    return client;
}

SocketClient SocketsService::connectSocket(std::string_view host, std::uint32_t port, const SocketsClient::SocketOptions& options, HaylenCallback events) {
    core::ContractCallback callback(events);
    Socket::Options settings{.security = ContractArguments::toEnum<Socket::Security>(options.security), .noDelay = options.noDelay};
    ContractArguments::set(settings.connectTimeout, options.connectTimeout);

    std::shared_ptr<Socket> socket = ContractArguments::checked([&] { return plugin.connectSocket(std::string(host), ContractArguments::readPort(port), std::move(settings)); });
    auto held = std::make_unique<HeldSocket>(*this, std::move(callback), std::move(socket));
    const SocketClient client = held->getClient();
    sockets.push_back(std::move(held));
    return client;
}

UdpSocketClient SocketsService::openUdpSocket(const SocketsClient::UdpSocketOptions& options, HaylenCallback events) {
    core::ContractCallback callback(events);
    UdpSocket::Options settings{.port = ContractArguments::readPort(options.port), .broadcast = options.broadcast, .receiveBuffer = options.receiveBuffer};
    ContractArguments::set(settings.host, options.host);

    std::shared_ptr<UdpSocket> socket = ContractArguments::checked([&] { return plugin.openUdpSocket(std::move(settings)); });
    auto held = std::make_unique<HeldUdpSocket>(*this, std::move(callback), std::move(socket));
    const UdpSocketClient client = held->getClient();
    sockets.push_back(std::move(held));
    return client;
}

std::uint64_t SocketsService::getOpenSocketCount() noexcept {
    return plugin.getOpenSocketCount();
}

void SocketsService::release(const Held& socket) noexcept {
    std::erase_if(sockets, [&socket](const std::unique_ptr<Held>& held) { return held.get() == &socket; });
}

} // namespace haylen::net
