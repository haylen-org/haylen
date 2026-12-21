#pragma once

#include <cstddef>
#include <map>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::platform {

// The WebTransport client of the page, which the web platform provides as `haylen.platform.WebTransports`. The `HaylenWebTransports` of `platform/web/haylen-runtime.js` keeps each `WebTransport` by the id of its connection, in the worker that runs the engine in the Worker mode, and reports its events through the exports of the module.
class BrowserWebTransports final : public WebTransportsProvider {
  public:
    // Whether the browser offers WebTransport where the engine runs, on the page or in the worker of the Worker mode, since the platform provides the service only there.
    [[nodiscard]] static bool isAvailable();

    [[nodiscard]] WebTransportConnectionClient open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) override;

    // Hands an event of the page to the connection with the id, which ignores it once the connection was released.
    void report(int connection, const WebTransportsClient::Event& event) const;

  private:
    // One connection of the page, which ends once the one who opened it releases it.
    class PageConnection final : public WebTransportConnectionProvider {
      public:
        PageConnection(BrowserWebTransports& owner, int value, HaylenCallback events);
        ~PageConnection() override;

        PageConnection(const PageConnection&) = delete;
        PageConnection& operator=(const PageConnection&) = delete;

        void write(WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) override;
        void release() noexcept override;

        void report(const WebTransportsClient::Event& event) const;

      private:
        BrowserWebTransports& transports;
        int id;
        core::ContractCallback listener;
    };

    std::map<int, PageConnection*> pageConnections;
    int nextId = 1;
};

} // namespace haylen::platform
