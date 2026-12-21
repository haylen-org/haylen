#include "platform/web/BrowserWebSockets.hpp"

#include <emscripten/emscripten.h>

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Json.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"

// clang-format off
EM_JS(void, haylen_js_socket_open, (int id, const char* url, const char* protocols), {
    Module.haylenRuntime.sockets.connect(id, UTF8ToString(url), JSON.parse(UTF8ToString(protocols)));
});

EM_JS(void, haylen_js_socket_send, (int id, const void* data, int size, int binary), {
    Module.haylenRuntime.sockets.send(id, HEAPU8.slice(data, data + size), binary !== 0);
});

EM_JS(void, haylen_js_socket_close, (int id, int code, const char* reason), {
    Module.haylenRuntime.sockets.close(id, code, UTF8ToString(reason));
});

EM_JS(double, haylen_js_socket_buffered, (int id), {
    return Module.haylenRuntime.sockets.bufferedAmount(id);
});

EM_JS(void, haylen_js_socket_release, (int id), {
    Module.haylenRuntime.sockets.release(id);
});
// clang-format on

namespace haylen::net {

platform::WebSocketConnectionClient BrowserWebSockets::open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) {
    std::vector<std::string> offered;
    offered.reserve(protocols.size());
    for (const HaylenString& protocol : protocols) {
        offered.emplace_back(core::ContractValues::fromC(protocol));
    }

    const int id = nextId++;
    auto* connection = new PageConnection(*this, id, events);
    connections.emplace(id, connection);
    haylen_js_socket_open(id, std::string(url).c_str(), core::Json(offered).dump().c_str());
    return connection->getClient();
}

void BrowserWebSockets::deliver(int connection, const platform::WebSocketsClient::Event& event) {
    platform::Process::getCurrent().getCapabilities().get<BrowserWebSockets>().report(connection, event);
}

void BrowserWebSockets::report(int connection, const platform::WebSocketsClient::Event& event) const {
    if (const auto found = connections.find(connection); found != connections.end()) {
        found->second->report(event);
    }
}

BrowserWebSockets::PageConnection::PageConnection(BrowserWebSockets& owner, int value, HaylenCallback events) : sockets(owner), id(value), listener(events) {}

BrowserWebSockets::PageConnection::~PageConnection() {
    sockets.connections.erase(id);
    haylen_js_socket_release(id);
}

void BrowserWebSockets::PageConnection::send(std::span<const std::byte> data, platform::WebSocketConnectionClient::MessageKind kind) {
    const bool binary = kind == platform::WebSocketConnectionClient::MessageKind::Binary;
    haylen_js_socket_send(id, data.data(), static_cast<int>(data.size()), binary ? 1 : 0);
}

void BrowserWebSockets::PageConnection::close(std::int32_t code, std::string_view reason) noexcept {
    haylen_js_socket_close(id, code, std::string(reason).c_str());
}

std::uint64_t BrowserWebSockets::PageConnection::getBufferedAmount() noexcept {
    return static_cast<std::uint64_t>(haylen_js_socket_buffered(id));
}

void BrowserWebSockets::PageConnection::release() noexcept {
    delete this;
}

void BrowserWebSockets::PageConnection::report(const platform::WebSocketsClient::Event& event) const {
    const HaylenPlatformWebSocketsEvent arguments = platform::WebSocketsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::net

// Entry points for the browser socket events, called by the `HaylenSockets` of `platform/web/haylen-runtime.js`.
extern "C" {

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_opened(int id, const char* protocol) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::net::BrowserWebSockets::deliver(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Opened, .text = protocol}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_received(int id, const char* data, int size, int binary) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::net::BrowserWebSockets::deliver(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Received, .data = std::as_bytes(std::span(data, static_cast<std::size_t>(size))), .message = binary != 0 ? haylen::platform::WebSocketConnectionClient::MessageKind::Binary : haylen::platform::WebSocketConnectionClient::MessageKind::Text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_closed(int id, int code, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::net::BrowserWebSockets::deliver(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Closed, .code = code, .text = reason}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::net::BrowserWebSockets::deliver(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Failed, .text = message}); });
}
}
