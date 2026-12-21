#include "core/SnapshotParts.hpp"

#include <utility>

namespace haylen::lua::core {

std::shared_ptr<haylen::core::Connection::Link> SnapshotParts::add(haylen::core::Snapshots& snapshots, std::string_view name, std::unique_ptr<haylen::core::SnapshotPartProvider> part, const haylen::core::Lifetime& owner) {
    // The parts that were removed or whose owners ended let their Lua values go first.
    for (const std::shared_ptr<Held>& held : parts) {
        if (!held->isConnected()) {
            held->disconnect();
        }
    }

    std::erase_if(parts, [](const std::shared_ptr<Held>& held) { return !held->isConnected(); });
    haylen::core::Connection connection = snapshots.add(name, part->getClient(), owner);
    auto held = std::make_shared<Held>(std::move(part), std::move(connection));
    parts.push_back(held);
    return held;
}

void SnapshotParts::clear() {
    for (const std::shared_ptr<Held>& held : parts) {
        held->disconnect();
    }

    parts.clear();
}

} // namespace haylen::lua::core
