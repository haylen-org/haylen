#include "net/WebTransportListener.hpp"

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::net {

// A build without QUIC, such as the page of a browser, opens no listener, so the server never holds sessions.
struct WebTransportListener::Connections {};

WebTransportListener::WebTransportListener(core::JobSystem&, const WebTransportServer::Options&, WebTransportServer&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform has no QUIC, as the page of a browser has not, so it opens no WebTransport server.");
}

WebTransportListener::~WebTransportListener() = default;

int WebTransportListener::getPort() const noexcept {
    return 0;
}

std::string WebTransportListener::getCertificateHash() const {
    return {};
}

void WebTransportListener::pump() {}

void WebTransportListener::flush() {}

void WebTransportListener::write(std::uint32_t, Peer::Channel, std::span<const std::byte>) {}

std::uint64_t WebTransportListener::getWaitingBytes(std::uint32_t) const noexcept {
    return 0;
}

void WebTransportListener::close(std::uint32_t, std::string_view) {}

double WebTransportListener::getRoundTrip(std::uint32_t) const noexcept {
    return 0.0;
}

float WebTransportListener::getLoss(std::uint32_t) const noexcept {
    return 0.0F;
}

void WebTransportListener::detach() noexcept {}

} // namespace haylen::net
