#include "net/SharedPeers.hpp"

#include <utility>

#include "haylen/net/PeersClient.hpp"

namespace haylen::net {

SharedPeers::SharedPeers() : registry("shared peer", "store-network.Match", PeersClient::kName, "The app or a plugin shares it first.") {}

void SharedPeers::start(core::LifetimesClient lifetimes) {
    registry.start(lifetimes);
}

void SharedPeers::stop() {
    entries.clear();
    registry.stop();
}

core::Connection SharedPeers::add(std::string_view name, PeerClient peer, const core::Lifetime& lifetime, const core::Lifetime& owner) {
    const core::Connection connection = entries.add(std::make_shared<Entry>(Entry{.name = std::string(name), .peer = peer}), owner);
    static_cast<void>(lifetime.onEnd([shared = connection]() mutable { shared.disconnect(); }));
    return connection;
}

std::optional<SharedPeers::Registry::Entry> SharedPeers::find(std::string_view name) const {
    if (!registry.contains(name)) {
        return std::nullopt;
    }

    return registry.resolve(name);
}

void SharedPeers::Names::addEntry(const std::shared_ptr<Entry>& entry) {
    entry->handle = registry.add(entry->name, entry->peer, 0);
}

void SharedPeers::Names::removeEntry(const Entry& entry) {
    registry.remove(entry.handle);
}

// Whoever holds a shared peer lets go of it, so another peer never goes on in its place.
bool SharedPeers::Names::takeOver(Entry&, Entry&) {
    return false;
}

} // namespace haylen::net
