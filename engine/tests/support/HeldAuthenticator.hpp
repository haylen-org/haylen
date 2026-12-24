#pragma once

#include <cstddef>
#include <deque>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorProvider.hpp"

namespace haylen::test {

// An authenticator that a test adds to `haylen.net.Authenticators` as a plugin adds the account of a store, which holds each sign-in until the test answers it, as a service whose screens the player goes through answers later, and answers them in the order they came.
class HeldAuthenticator final : public net::AuthenticatorProvider {
  public:
    void signIn(const core::Variant& options, HaylenCallback done) override;

    void signOut() override {
        ++signOuts;
    }

    [[nodiscard]] std::size_t getWaitingCount() const noexcept {
        return pending.size();
    }

    [[nodiscard]] const core::Variant& getLastOptions() const noexcept {
        return lastOptions;
    }

    [[nodiscard]] std::size_t getSignOutCount() const noexcept {
        return signOuts;
    }

    // Lets every sign-in go without an answer.
    void drop() {
        pending.clear();
    }

    // Answers the sign-in that waits longest, with the ticket as the bytes of a text.
    void answer(net::AuthenticatorClient::Outcome outcome, std::string_view account, std::string_view name, std::string_view ticket);

  private:
    std::deque<core::ContractCallback> pending;
    core::Variant lastOptions;
    std::size_t signOuts = 0;
};

} // namespace haylen::test
