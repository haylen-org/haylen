#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "net/WebSocketTransport.hpp"

namespace haylen::net {

// Runs a WebSocket on the service `haylen.platform.WebSockets` of the platform, such as the WebSocket of the page in the browser, which reports its events on the frame thread and applies its own limits. Destroying it releases the connection, which reports nothing more.
class ContractWebSocket final : public WebSocketTransport {
  public:
    ContractWebSocket(platform::WebSocketsClient service, const std::string& url, const std::vector<std::string>& protocols, Sink sink);
    ~ContractWebSocket() override;

    ContractWebSocket(const ContractWebSocket&) = delete;
    ContractWebSocket& operator=(const ContractWebSocket&) = delete;

    void send(std::string data, bool binary) override;

    // The service has no ping, since the WebSocket of a browser answers the pings of a server on its own but cannot send one.
    void ping(std::string payload) override;
    void close(int code, std::string reason) override;
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept override;

  private:
    static constexpr int kAbnormalClosure = 1006;

    [[nodiscard]] static Event translate(const platform::WebSocketsClient::Event& event);

    platform::WebSocketConnectionClient connection;
};

} // namespace haylen::net
