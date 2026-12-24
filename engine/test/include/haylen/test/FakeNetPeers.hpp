// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `75636afa29a44533f3efaa23e068f03d7516194a49eee0ecaff3dd39d14d0f23`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/PeersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Peers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetPeers final : public haylen::net::PeersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::net::PeerClient peer, HaylenOwner owner)> add;
        std::function<void(HaylenHandle peer)> remove;
        std::function<haylen::net::PeerClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::net::PeerClient peer, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, peer, owner);
        }
        return {};
    }

    void remove(HaylenHandle peer) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(peer);
        }
    }

    [[nodiscard]] haylen::net::PeerClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
