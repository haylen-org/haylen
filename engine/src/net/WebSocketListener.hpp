#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/net/WebSocketServer.hpp"

namespace varn::http {
struct HttpRequest;
class WebSocketConnection;
} // namespace varn::http

namespace haylen::net {

// The listening socket and the connections of a `WebSocketServer`, which the build takes from the HTTP server of Varn where the platform accepts connections and from `unavailable` elsewhere. Each connection carries the ID of its player, and every call of the listener into its server comes on the thread that polls the event loop and only while the server lives.
class WebSocketListener final {
  public:
    // Starts listening. Throws `core::ContractError` with `unsupported` on a platform that accepts no connections and `std::runtime_error` with the reason when it cannot listen.
    WebSocketListener(core::JobSystem& jobs, const WebSocketServer::Options& options, std::weak_ptr<WebSocketServer> owner);

    // Ends every connection at once and stops listening, so no call reaches the server after.
    ~WebSocketListener();

    WebSocketListener(const WebSocketListener&) = delete;
    WebSocketListener& operator=(const WebSocketListener&) = delete;

    [[nodiscard]] int getPort() const noexcept;

    void sendText(std::uint32_t player, std::string text);
    void sendBinary(std::uint32_t player, std::span<const std::byte> data);

    // Writes now what waits for every client, as far as the system takes it.
    void flush();

    // The bytes of the messages that wait for the client to take them.
    [[nodiscard]] std::uint64_t getWaitingBytes(std::uint32_t player) const;

    // Ends the connection of the player with the code and the reason, and nothing of it reaches the server after.
    void close(std::uint32_t player, int code, std::string_view reason);

  private:
    struct Connections;

    // Finds the listener of the server while it still holds the connection of the player, so a connection that the server ended reaches it no more.
    [[nodiscard]] static WebSocketListener* findOpen(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player);

    static void accept(const std::weak_ptr<WebSocketServer>& owner, std::string_view address, const std::shared_ptr<varn::http::WebSocketConnection>& connection);

    // The host of the address with its port that the HTTP server names, such as `192.168.0.2:4000` or `[::1]:4000`.
    [[nodiscard]] static std::string_view getHost(std::string_view address) noexcept;

    static void deliver(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player, const std::string& message, bool binary);
    static void end(const std::weak_ptr<WebSocketServer>& owner, std::uint32_t player);

    std::unique_ptr<Connections> connections;
};

} // namespace haylen::net
