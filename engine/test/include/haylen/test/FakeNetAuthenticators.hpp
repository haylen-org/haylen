// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `d9e3f6d6b24ad71f3cd3be5d36221d48b19280987abea2018a8f71895d80693e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/AuthenticatorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Authenticators`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetAuthenticators final : public haylen::net::AuthenticatorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::net::AuthenticatorClient authenticator, HaylenOwner owner)> add;
        std::function<void(HaylenHandle authenticator)> remove;
        std::function<haylen::net::AuthenticatorClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::net::AuthenticatorClient authenticator, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, authenticator, owner);
        }
        return {};
    }

    void remove(HaylenHandle authenticator) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(authenticator);
        }
    }

    [[nodiscard]] haylen::net::AuthenticatorClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
