// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `cd93cbc03aaf4cdcf6b7e0b02d25a7de6fbdba900632d2a219c36d5d598283bf`.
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

    HaylenHandle add(std::string_view name, haylen::net::PeerClient peer, HaylenOwner owner) override {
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
