#pragma once

#include <memory>
#include <utility>

#include "haylen/net/StateReplicator.hpp"
#include "net/StateTables.hpp"

namespace haylen::lua::net {

// A state replicator with the tables of the script that hold its objects, which outlive the subjects of the replicator.
struct ScriptedStateReplicator final {
    explicit ScriptedStateReplicator(haylen::net::StateReplicator::Options options) : replicator(std::make_shared<haylen::net::StateReplicator>(std::move(options))) {}

    StateTables tables;
    std::shared_ptr<haylen::net::StateReplicator> replicator;
};

} // namespace haylen::lua::net
