// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d8a541483db3c9c3e1208dc4471e5d607d0495ca1d5cc53c5288a0f369f80b58`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WebTransports`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWebTransports final : public haylen::platform::WebTransportsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::WebTransportConnectionClient(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::WebTransportConnectionClient open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(url, serverCertificateHashes, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
