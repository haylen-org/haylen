// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `e3787e6ee0377270913202802a3ce21166666e959c78ec901ed222f3c5d5ed69`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/UsersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Users`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputUsers final : public haylen::input::UsersProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(const haylen::input::UsersClient::Pairing& pairing, HaylenOwner owner)> add;
        std::function<void(std::uint32_t user, const haylen::input::UsersClient::Pairing& pairing)> pair;
        std::function<void(std::uint32_t user)> remove;
        std::function<std::uint32_t(std::uint32_t gamepad)> getGamepadUser;
        std::function<bool(std::uint32_t user)> isLost;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t add(const haylen::input::UsersClient::Pairing& pairing, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(pairing, owner);
        }
        return {};
    }

    void pair(std::uint32_t user, const haylen::input::UsersClient::Pairing& pairing) override {
        calls.emplace_back("pair");
        if (answers.pair) {
            answers.pair(user, pairing);
        }
    }

    void remove(std::uint32_t user) noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(user);
        }
    }

    [[nodiscard]] std::uint32_t getGamepadUser(std::uint32_t gamepad) noexcept override {
        calls.emplace_back("getGamepadUser");
        if (answers.getGamepadUser) {
            return answers.getGamepadUser(gamepad);
        }
        return {};
    }

    [[nodiscard]] bool isLost(std::uint32_t user) override {
        calls.emplace_back("isLost");
        if (answers.isLost) {
            return answers.isLost(user);
        }
        return {};
    }
};

} // namespace haylen::test
