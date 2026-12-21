#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketConnectionProvider.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "haylen/platform/WebSocketsProvider.hpp"

namespace haylen::net {

// The WebSockets of the page, which the web platform provides as `haylen.platform.WebSockets`, since a page opens no socket of its own. The `HaylenSockets` of `platform/web/haylen-runtime.js` keeps each WebSocket of the browser by the id of its connection and reports its events through the exports of the module.
class BrowserWebSockets final : public platform::WebSocketsProvider {
  public:
    [[nodiscard]] platform::WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) override;

    // Hands an event of the page to the connection with the id of the WebSockets of the process, which ignores it once the connection was released. The exports of the module carry no data pointer, so they reach the WebSockets through the process.
    static void deliver(int connection, const platform::WebSocketsClient::Event& event);

  private:
    // One WebSocket of the page, which ends once the one who opened it releases it.
    class PageConnection final : public platform::WebSocketConnectionProvider {
      public:
        PageConnection(BrowserWebSockets& owner, int value, HaylenCallback events);
        ~PageConnection() override;

        PageConnection(const PageConnection&) = delete;
        PageConnection& operator=(const PageConnection&) = delete;

        void send(std::span<const std::byte> data, platform::WebSocketConnectionClient::MessageKind kind) override;
        void close(std::int32_t code, std::string_view reason) noexcept override;
        [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override;
        void release() noexcept override;

        void report(const platform::WebSocketsClient::Event& event) const;

      private:
        BrowserWebSockets& sockets;
        int id;
        core::ContractCallback listener;
    };

    void report(int connection, const platform::WebSocketsClient::Event& event) const;

    std::map<int, PageConnection*> connections;
    int nextId = 1;
};

} // namespace haylen::net
