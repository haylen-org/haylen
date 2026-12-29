#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::platform::web {

// The WebTransport client of the page, which the web platform provides as `haylen.platform.WebTransports`. The `HaylenWebTransports` of `platform/web/haylen-runtime.js` keeps each `WebTransport` by the ID of its connection, in the worker that runs the engine in the Worker mode, and reports its events through the exports of the module.
class WebTransports final : public WebTransportsProvider {
  public:
    // Whether the browser offers WebTransport where the engine runs, on the page or in the worker of the Worker mode, since the platform provides the service only there.
    [[nodiscard]] static bool isAvailable();

    [[nodiscard]] WebTransportConnectionClient open(const WebTransportsClient::Request& request, HaylenCallback events) override;

    // Hands an event of the page to the connection with the ID, which ignores it once the connection was released.
    void report(int connection, const WebTransportsClient::Event& event) const;

  private:
    // One connection of the page, which ends once the one who opened it releases it and its last event returned.
    class PageConnection final : public WebTransportConnectionProvider {
      public:
        PageConnection(WebTransports& owner, int value, HaylenCallback events);

        PageConnection(const PageConnection&) = delete;
        PageConnection& operator=(const PageConnection&) = delete;

        [[nodiscard]] std::int64_t openStream(const WebTransportConnectionClient::StreamOptions& options) override;
        void write(std::int64_t stream, std::span<const std::byte> data) override;
        void finishStream(std::int64_t stream) override;
        void resetStream(std::int64_t stream, std::uint32_t errorCode) override;
        void sendDatagram(std::span<const std::byte> data) override;
        [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override;
        void close(std::uint32_t errorCode, std::string_view reason) noexcept override;
        void release() noexcept override;

        void report(const WebTransportsClient::Event& event) const;

      private:
        WebTransports& transports;
        int id;
        core::ContractCallback listener;
    };

    std::map<int, std::shared_ptr<PageConnection>> pageConnections;
    int nextId = 1;
};

} // namespace haylen::platform::web
