#include "support/HeldAuthenticator.hpp"

#include <span>
#include <stdexcept>
#include <utility>

namespace haylen::test {

void HeldAuthenticator::signIn(const core::Variant& options, HaylenCallback done) {
    pending.emplace_back(done);
    lastOptions = options;
}

void HeldAuthenticator::answer(std::string_view account, std::string_view name, std::string_view ticket) {
    settle({.account = account, .name = name, .ticket = std::as_bytes(std::span(ticket))});
}

void HeldAuthenticator::fail(std::string_view code, std::string_view message) {
    settle({.code = code, .message = message});
}

void HeldAuthenticator::settle(const net::AuthenticatorClient::SignIn& signIn) {
    if (pending.empty()) {
        throw std::logic_error("No sign-in waits for an answer.");
    }

    const core::ContractCallback done = std::move(pending.front());
    pending.pop_front();
    done.invoke(net::AuthenticatorClient::SignIn::toC(signIn).header);
}

} // namespace haylen::test
