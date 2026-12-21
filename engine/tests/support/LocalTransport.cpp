#include "support/LocalTransport.hpp"

#include "haylen/core/ContractError.hpp"

namespace haylen::test {

net::PeerClient LocalTransport::open(net::PeerClient::Role role, const core::Variant& options) {
    if (!options.isNil() && options.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The local transport takes a map of options.");
    }

    lastOptions = options;
    peers.push_back(std::make_unique<Forwarded>(network->addPeer(role), released));
    return peers.back()->getClient();
}

} // namespace haylen::test
