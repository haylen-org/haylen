#pragma once

#include <memory>

#include "haylen/core/Connection.hpp"
#include "haylen/net/WebTransport.hpp"

namespace haylen::net {

// Ties a WebTransport session to an owner, which closes the session with the code 0 when it ends.
class WebTransportLink final : public core::Connection::Link {
  public:
    explicit WebTransportLink(std::weak_ptr<WebTransport> value) : transport(std::move(value)) {}

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override;
    void setBlocked(bool) override {}
    [[nodiscard]] bool isBlocked() const noexcept override {
        return false;
    }

  private:
    std::weak_ptr<WebTransport> transport;
};

} // namespace haylen::net
