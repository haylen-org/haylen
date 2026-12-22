// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `97103394ec4168f7e1e49feee699ecce4629879001b6d644ba61d60ff58d60fa`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::net::AuthenticatorClient authenticator, HaylenOwner owner) override {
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
