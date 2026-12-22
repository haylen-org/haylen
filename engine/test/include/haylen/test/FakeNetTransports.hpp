// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `fe6915a2ff4cf10986ae58aae7e51d61521dd1da9e8cc2b5685824dcc9600384`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::net::TransportClient transport, HaylenOwner owner) override {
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
