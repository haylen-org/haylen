#include "platform/web/BrowserWebTransports.hpp"

#include <emscripten/emscripten.h>

#include <string>
#include <vector>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Json.hpp"

// clang-format off
EM_JS(int, haylen_js_transport_available, (), {
    return typeof WebTransport === "undefined" ? 0 : 1;
});

EM_JS(void, haylen_js_transport_open, (int id, const char* url, const char* hashes), {
    Module.haylenRuntime.webTransports.connect(id, UTF8ToString(url), JSON.parse(UTF8ToString(hashes)));
});

EM_JS(void, haylen_js_transport_write, (int id, int stream, const void* data, int size), {
    Module.haylenRuntime.webTransports.write(id, stream, HEAPU8.slice(data, data + size));
});

EM_JS(void, haylen_js_transport_release, (int id), {
    Module.haylenRuntime.webTransports.release(id);
});
// clang-format on

namespace haylen::platform {

bool BrowserWebTransports::isAvailable() {
    return haylen_js_transport_available() != 0;
}

// The page opens the session after the call returns, so an address that the browser refuses reports the failure and the end of the session through its events.
WebTransportConnectionClient BrowserWebTransports::open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) {
    std::vector<std::string> hashes;
    hashes.reserve(serverCertificateHashes.size());
    for (const HaylenString& hash : serverCertificateHashes) {
        hashes.emplace_back(core::ContractValues::fromC(hash));
    }

    const int id = nextId++;
    auto* connection = new PageConnection(*this, id, events);
    pageConnections.emplace(id, connection);
    haylen_js_transport_open(id, std::string(url).c_str(), core::Json(hashes).dump().c_str());
    return connection->getClient();
}

void BrowserWebTransports::report(int connection, const WebTransportsClient::Event& event) const {
    if (const auto found = pageConnections.find(connection); found != pageConnections.end()) {
        found->second->report(event);
    }
}

BrowserWebTransports::PageConnection::PageConnection(BrowserWebTransports& owner, int value, HaylenCallback events) : transports(owner), id(value), listener(events) {}

BrowserWebTransports::PageConnection::~PageConnection() {
    transports.pageConnections.erase(id);
    haylen_js_transport_release(id);
}

void BrowserWebTransports::PageConnection::write(WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) {
    haylen_js_transport_write(id, static_cast<int>(stream), data.data(), static_cast<int>(data.size()));
}

void BrowserWebTransports::PageConnection::release() noexcept {
    delete this;
}

void BrowserWebTransports::PageConnection::report(const WebTransportsClient::Event& event) const {
    const HaylenPlatformWebTransportsEvent arguments = WebTransportsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::platform
