// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `7d4917f352f1ccc528fecc2c9aa1cc1e5c333cd112f157d8aac957fafbe215a8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/SocketsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Sockets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetSockets final : public haylen::net::SocketsProvider {
  public:
    struct Answers {
        std::function<haylen::net::WebSocketClient(std::string_view url, const haylen::net::SocketsClient::WebSocketOptions& options, HaylenCallback events)> connectWebSocket;
        std::function<haylen::net::SocketClient(std::string_view host, std::uint32_t port, const haylen::net::SocketsClient::SocketOptions& options, HaylenCallback events)> connectSocket;
        std::function<haylen::net::UdpSocketClient(const haylen::net::SocketsClient::UdpSocketOptions& options, HaylenCallback events)> openUdpSocket;
        std::function<std::uint64_t()> getOpenSocketCount;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::WebSocketClient connectWebSocket(std::string_view url, const haylen::net::SocketsClient::WebSocketOptions& options, HaylenCallback events) override {
        calls.emplace_back("connectWebSocket");
        if (answers.connectWebSocket) {
            return answers.connectWebSocket(url, options, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    [[nodiscard]] haylen::net::SocketClient connectSocket(std::string_view host, std::uint32_t port, const haylen::net::SocketsClient::SocketOptions& options, HaylenCallback events) override {
        calls.emplace_back("connectSocket");
        if (answers.connectSocket) {
            return answers.connectSocket(host, port, options, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    [[nodiscard]] haylen::net::UdpSocketClient openUdpSocket(const haylen::net::SocketsClient::UdpSocketOptions& options, HaylenCallback events) override {
        calls.emplace_back("openUdpSocket");
        if (answers.openUdpSocket) {
            return answers.openUdpSocket(options, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    [[nodiscard]] std::uint64_t getOpenSocketCount() noexcept override {
        calls.emplace_back("getOpenSocketCount");
        if (answers.getOpenSocketCount) {
            return answers.getOpenSocketCount();
        }
        return {};
    }
};

} // namespace haylen::test
