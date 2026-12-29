#include "runtime/web/WebTransports.hpp"

#include <emscripten/emscripten.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Json.hpp"

// clang-format off
EM_JS(int, haylen_js_transport_available, (), {
    return typeof WebTransport === "undefined" ? 0 : 1;
});

EM_JS(void, haylen_js_transport_open, (int id, const char* url, const char* hashes), {
    Module.haylenRuntime.webTransports.connect(id, UTF8ToString(url), JSON.parse(UTF8ToString(hashes)));
});

EM_JS(int, haylen_js_transport_open_stream, (int id, int bidirectional), {
    return Module.haylenRuntime.webTransports.openStream(id, bidirectional !== 0);
});

EM_JS(void, haylen_js_transport_write, (int id, int stream, const void* data, int size), {
    Module.haylenRuntime.webTransports.write(id, stream, HEAPU8.slice(data, data + size));
});

EM_JS(void, haylen_js_transport_finish, (int id, int stream), {
    Module.haylenRuntime.webTransports.finish(id, stream);
});

EM_JS(void, haylen_js_transport_reset, (int id, int stream, unsigned int code), {
    Module.haylenRuntime.webTransports.reset(id, stream, code >>> 0);
});

EM_JS(void, haylen_js_transport_send_datagram, (int id, const void* data, int size), {
    Module.haylenRuntime.webTransports.sendDatagram(id, HEAPU8.slice(data, data + size));
});

EM_JS(double, haylen_js_transport_buffered_amount, (int id), {
    return Module.haylenRuntime.webTransports.getBufferedAmount(id);
});

EM_JS(void, haylen_js_transport_close, (int id, unsigned int code, const char* reason, int size), {
    Module.haylenRuntime.webTransports.close(id, code >>> 0, UTF8ToString(reason, size));
});
// clang-format on

namespace haylen::platform::web {

bool WebTransports::isAvailable() {
    return haylen_js_transport_available() != 0;
}

// The page opens the session after the call returns, so an address that the browser refuses reports the failure and the end of the session through its events.
WebTransportConnectionClient WebTransports::open(const WebTransportsClient::Request& request, HaylenCallback events) {
    const int id = nextId++;
    auto connection = std::make_shared<PageConnection>(*this, id, events);
    if (!request.headers.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The page of a browser sends no headers with a WebTransport session. Carry their values in the address or in the first bytes of a stream.");
    }

    std::vector<std::string> hashes;
    hashes.reserve(request.serverCertificateHashes.size());
    for (const HaylenString& hash : request.serverCertificateHashes) {
        hashes.emplace_back(core::ContractValues::fromC(hash));
    }

    const WebTransportConnectionClient client = connection->getClient();
    pageConnections.emplace(id, std::move(connection));
    haylen_js_transport_open(id, std::string(request.url).c_str(), core::Json(hashes).dump().c_str());
    return client;
}

// The connection lasts until its listener returns, which may release it.
void WebTransports::report(int connection, const WebTransportsClient::Event& event) const {
    if (const auto found = pageConnections.find(connection); found != pageConnections.end()) {
        const std::shared_ptr<PageConnection> held = found->second;
        held->report(event);
    }
}

WebTransports::PageConnection::PageConnection(WebTransports& owner, int value, HaylenCallback events) : transports(owner), id(value), listener(events) {}

std::int64_t WebTransports::PageConnection::openStream(const WebTransportConnectionClient::StreamOptions& options) {
    const int stream = haylen_js_transport_open_stream(id, options.bidirectional ? 1 : 0);
    if (stream < 0) {
        throw std::runtime_error("The WebTransport session ended.");
    }

    return stream;
}

void WebTransports::PageConnection::write(std::int64_t stream, std::span<const std::byte> data) {
    haylen_js_transport_write(id, static_cast<int>(stream), data.data(), static_cast<int>(data.size()));
}

void WebTransports::PageConnection::finishStream(std::int64_t stream) {
    haylen_js_transport_finish(id, static_cast<int>(stream));
}

void WebTransports::PageConnection::resetStream(std::int64_t stream, std::uint32_t errorCode) {
    haylen_js_transport_reset(id, static_cast<int>(stream), errorCode);
}

void WebTransports::PageConnection::sendDatagram(std::span<const std::byte> data) {
    haylen_js_transport_send_datagram(id, data.data(), static_cast<int>(data.size()));
}

std::uint64_t WebTransports::PageConnection::getBufferedAmount() noexcept {
    return static_cast<std::uint64_t>(haylen_js_transport_buffered_amount(id));
}

void WebTransports::PageConnection::close(std::uint32_t errorCode, std::string_view reason) noexcept {
    haylen_js_transport_close(id, errorCode, reason.data(), static_cast<int>(reason.size()));
}

void WebTransports::PageConnection::release() noexcept {
    close(0, {});
    transports.pageConnections.erase(id);
}

void WebTransports::PageConnection::report(const WebTransportsClient::Event& event) const {
    const HaylenPlatformWebTransportsEvent arguments = WebTransportsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::platform::web
