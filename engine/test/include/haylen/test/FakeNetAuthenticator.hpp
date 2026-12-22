// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e3dd5da7825571b00e13f205603edf51e0fb38987378b8ffea9a3fdbcd4285d2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/AuthenticatorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Authenticator`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetAuthenticator final : public haylen::net::AuthenticatorProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::Variant& options, HaylenCallback done)> signIn;
        std::function<void()> signOut;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void signIn(const haylen::core::Variant& options, HaylenCallback done) override {
        calls.emplace_back("signIn");
        if (answers.signIn) {
            answers.signIn(options, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    void signOut() override {
        calls.emplace_back("signOut");
        if (answers.signOut) {
            answers.signOut();
        }
    }
};

} // namespace haylen::test
