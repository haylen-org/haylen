// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `3bab443dbde629c3ae7ca6815afa35d9a22087f50bf8d8143b2dbf45794c62be`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/LobbyProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Lobby`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetLobby final : public haylen::net::LobbyProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::Variant& data)> replaceData;
        std::function<void(const haylen::core::Variant& data)> replaceMemberData;
        std::function<void(std::string_view member)> removeMember;
        std::function<void(std::string_view member)> transferOwnership;
        std::function<void(bool locked)> setLocked;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void replaceData(const haylen::core::Variant& data) override {
        calls.emplace_back("replaceData");
        if (answers.replaceData) {
            answers.replaceData(data);
        }
    }

    void replaceMemberData(const haylen::core::Variant& data) override {
        calls.emplace_back("replaceMemberData");
        if (answers.replaceMemberData) {
            answers.replaceMemberData(data);
        }
    }

    void removeMember(std::string_view member) override {
        calls.emplace_back("removeMember");
        if (answers.removeMember) {
            answers.removeMember(member);
        }
    }

    void transferOwnership(std::string_view member) override {
        calls.emplace_back("transferOwnership");
        if (answers.transferOwnership) {
            answers.transferOwnership(member);
        }
    }

    void setLocked(bool locked) override {
        calls.emplace_back("setLocked");
        if (answers.setLocked) {
            answers.setLocked(locked);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
