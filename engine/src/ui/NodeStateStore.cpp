#include "haylen/ui/NodeStateStore.hpp"

#include <utility>

namespace haylen::ui {

void NodeStateStore::save(NodeKey key, State state) {
    states.insert_or_assign(key, std::move(state));
}

std::optional<NodeStateStore::State> NodeStateStore::take(NodeKey key) {
    const auto found = states.find(key);
    if (found == states.end()) {
        return std::nullopt;
    }

    State state = std::move(found->second);
    states.erase(found);
    return state;
}

} // namespace haylen::ui
