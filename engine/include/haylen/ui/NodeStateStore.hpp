#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "haylen/text/Selection.hpp"
#include "haylen/ui/NodeKey.hpp"

namespace haylen::ui {

class PlatformView;
class RuntimeFocus;

// Keeps what the person did to the nodes of a GUI that the app did not set, by the keys of the nodes, while the GUI builds a part of its tree again or a hot reload builds the GUI again, so a node that takes the place of one that left goes on where that one was: the place of its scroll, the items it shows open, the items it selects and the text it selects while it edits.
class NodeStateStore final {
  public:
    // The state of one node, where what a kind does not keep stays empty.
    struct State {
        // The place of a collection among its items: the item at the start of its view with its distance from there, and the item with the focus.
        struct Place {
            std::string item;
            float distance = 0.0F;
            std::string focused;
        };

        std::optional<double> scrollOffset;
        std::optional<std::set<std::string, std::less<>>> expanded;
        std::optional<Place> place;
        std::optional<std::vector<std::string>> selection;

        // The selection of the text of a field that edits.
        std::optional<text::Selection> textSelection;

        // The view of the platform that a `nativeView` node shows, which the node that takes its place shows on.
        std::shared_ptr<PlatformView> nativeView;

        // The input of the player that a `runtimeView` node gives the embedded app it shows, which the node that takes its place keeps giving.
        std::shared_ptr<RuntimeFocus> runtimeFocus;

        [[nodiscard]] bool isEmpty() const noexcept {
            return !scrollOffset && !expanded && !place && !selection && !textSelection && nativeView == nullptr && runtimeFocus == nullptr;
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
