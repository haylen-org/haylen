// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `142babab4febe0c0650f94b9d6194e0b0e2223c44940751ef6eaf1e9fce01397`.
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
        std::function<void(const haylen::core::Variant& data)> setData;
        std::function<void(const haylen::core::Variant& data)> setMemberData;
        std::function<void(std::string_view member)> removeMember;
        std::function<void(std::string_view member)> transferOwnership;
        std::function<void(bool locked)> setLocked;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setData(const haylen::core::Variant& data) override {
        calls.emplace_back("setData");
        if (answers.setData) {
            answers.setData(data);
        }
    }

    void setMemberData(const haylen::core::Variant& data) override {
        calls.emplace_back("setMemberData");
        if (answers.setMemberData) {
            answers.setMemberData(data);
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
