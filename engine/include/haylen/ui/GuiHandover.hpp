#pragma once

#include <optional>
#include <vector>

#include "haylen/ui/NodeKey.hpp"
#include "haylen/ui/NodeStateStore.hpp"

namespace haylen::ui {

class Context;
class Gui;

// Hands what the person did to the GUIs over to the GUIs that a hot reload builds in their place, so an app that mounts its GUIs again after a reload keeps their focus, the places of their scrolls, what they show open and what they select. The GUIs that show as the reload begins are kept, and each GUI that mounts before the next frame takes over from the first kept GUI whose root has the key of its root, in the order they were kept.
class GuiHandover final {
  public:
    // What the person did to the nodes of one GUI: the kept state of every node by its key, and the key of the node with the focus.
    struct Kept {
        NodeKey root;
        NodeStateStore states{};
        std::optional<NodeKey> focused{};
    };

    void keep(const Gui& gui);
    void give(Context& context, Gui& gui);
    void clear() noexcept {
        kept.clear();
    }

  private:
    std::vector<Kept> kept;
};

} // namespace haylen::ui
