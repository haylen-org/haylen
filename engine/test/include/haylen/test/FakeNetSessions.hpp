// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `3a1a575ad3722b7fde5622f3443d3bc6eab4cce90599296acf1b3cff77f6fb9e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/SessionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Sessions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetSessions final : public haylen::net::SessionsProvider {
  public:
    struct Answers {
        std::function<haylen::net::KeyPair()> makeKeyPair;
        std::function<haylen::net::SessionClient(const haylen::net::SessionsClient::UdpOptions& options)> openUdp;
        std::function<haylen::net::SessionClient(const haylen::net::SessionsClient::WebSocketOptions& options)> openWebSocket;
        std::function<haylen::net::SessionClient(const haylen::net::SessionsClient::WebRtcOptions& options)> openWebRtc;
        std::function<haylen::net::SessionClient(const haylen::net::SessionsClient::DirectOptions& options)> openDirect;
        std::function<haylen::net::SessionClient(const haylen::net::SessionsClient::WebTransportOptions& options)> openWebTransport;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::KeyPair makeKeyPair() override {
        calls.emplace_back("makeKeyPair");
        if (answers.makeKeyPair) {
            return answers.makeKeyPair();
        }
        return {};
    }

    [[nodiscard]] haylen::net::SessionClient openUdp(const haylen::net::SessionsClient::UdpOptions& options) override {
        calls.emplace_back("openUdp");
        if (answers.openUdp) {
            return answers.openUdp(options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::SessionClient openWebSocket(const haylen::net::SessionsClient::WebSocketOptions& options) override {
        calls.emplace_back("openWebSocket");
        if (answers.openWebSocket) {
            return answers.openWebSocket(options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::SessionClient openWebRtc(const haylen::net::SessionsClient::WebRtcOptions& options) override {
        calls.emplace_back("openWebRtc");
        if (answers.openWebRtc) {
            return answers.openWebRtc(options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::SessionClient openDirect(const haylen::net::SessionsClient::DirectOptions& options) override {
        calls.emplace_back("openDirect");
        if (answers.openDirect) {
            return answers.openDirect(options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::SessionClient openWebTransport(const haylen::net::SessionsClient::WebTransportOptions& options) override {
        calls.emplace_back("openWebTransport");
        if (answers.openWebTransport) {
            return answers.openWebTransport(options);
        }
        return {};
    }
};

} // namespace haylen::test
