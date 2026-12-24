// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `5189b07c3d85301d7840bda21e8dcbfa075a05d49c2821006ab015756798a51a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/TransportsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Transports`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetTransports final : public haylen::net::TransportsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::net::TransportClient transport, HaylenOwner owner)> add;
        std::function<void(HaylenHandle transport)> remove;
        std::function<haylen::net::TransportClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::net::TransportClient transport, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, transport, owner);
        }
        return {};
    }

    void remove(HaylenHandle transport) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(transport);
        }
    }

    [[nodiscard]] haylen::net::TransportClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
