#include "support/HeldAuthenticator.hpp"

#include <span>
#include <stdexcept>
#include <utility>

namespace haylen::test {

void HeldAuthenticator::signIn(const core::Variant& options, HaylenCallback done) {
    pending.emplace_back(done);
    lastOptions = options;
}

void HeldAuthenticator::answer(net::AuthenticatorClient::Outcome outcome, std::string_view account, std::string_view name, std::string_view ticket) {
    if (pending.empty()) {
        throw std::logic_error("No sign-in waits for an answer.");
    }

    const core::ContractCallback done = std::move(pending.front());
    pending.pop_front();
    const std::string_view message = outcome == net::AuthenticatorClient::Outcome::Failed ? "The service of the account is down." : "";
    const net::AuthenticatorClient::SignIn signIn{.outcome = outcome, .account = account, .name = name, .ticket = std::as_bytes(std::span(ticket)), .message = message};
    done.invoke(net::AuthenticatorClient::SignIn::toC(signIn).header);
}

} // namespace haylen::test
