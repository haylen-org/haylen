#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>

#include "haylen/ui/NodeKey.hpp"

namespace haylen::ui {

// Keeps what the person did to the nodes of a GUI that the app did not set, by the keys of the nodes, while the GUI builds a part of its tree again, so a node that takes the place of one that left goes on where that one was: the place of its scroll and the items it shows open.
class NodeStateStore final {
  public:
    // The state of one node, where what a kind does not keep stays empty.
    struct State {
        std::optional<double> scrollOffset;
        std::optional<std::set<std::string, std::less<>>> expanded;

        [[nodiscard]] bool isEmpty() const noexcept {
            return !scrollOffset && !expanded;
        }
    };

    void save(NodeKey key, State state);

    // Hands over the state of the key, which leaves the store, or nothing when no node of that key kept one.
    [[nodiscard]] std::optional<State> take(NodeKey key);

    // Forgets the states that no node took, once a rebuild placed every node it made.
    void clear() noexcept {
        states.clear();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return states.size();
    }

  private:
    std::unordered_map<NodeKey, State, NodeKey::Hash> states;
};

} // namespace haylen::ui
