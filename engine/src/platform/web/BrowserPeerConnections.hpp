#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionProvider.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"

namespace haylen::platform {

// The WebRTC connections of the page, which the web platform provides as `haylen.platform.PeerConnections`. Browsers run WebRTC only on the page, so the `HaylenPeerConnections` of `platform/web/haylen-page.js` keeps each `RTCPeerConnection` by the id of its connection, also in the Worker mode, and reports its events through the exports of the module.
class BrowserPeerConnections final : public PeerConnectionsProvider {
  public:
    [[nodiscard]] PeerConnectionClient open(std::string_view configuration, HaylenCallback events) override;

    // Hands an event of the page to the connection with the id, which ignores it once the connection was released.
    void report(int connection, const PeerConnectionsClient::Event& event) const;

  private:
    // One connection of the page, which ends once the one who opened it releases it.
    class PageConnection final : public PeerConnectionProvider {
      public:
        PageConnection(BrowserPeerConnections& owner, int value, HaylenCallback events);
        ~PageConnection() override;

        PageConnection(const PageConnection&) = delete;
        PageConnection& operator=(const PageConnection&) = delete;

        void offer() override;
        void signal(std::string_view text) override;
        void send(PeerConnectionClient::Channel channel, std::span<const std::byte> data) override;
        void release() noexcept override;

        void report(const PeerConnectionsClient::Event& event) const;

      private:
        BrowserPeerConnections& connections;
        int id;
        core::ContractCallback listener;
    };

    std::map<int, PageConnection*> pageConnections;
    int nextId = 1;
};

} // namespace haylen::platform
