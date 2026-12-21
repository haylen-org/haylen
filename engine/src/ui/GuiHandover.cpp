#include "haylen/ui/GuiHandover.hpp"

#include <algorithm>

#include "haylen/ui/Gui.hpp"

namespace haylen::ui {

void GuiHandover::keep(const Gui& gui) {
    kept.push_back(gui.saveHandover());
}

void GuiHandover::give(Context& context, Gui& gui) {
    const NodeKey root = gui.getRoot().getKey();
    const auto found = std::ranges::find(kept, root, &Kept::root);
    if (found == kept.end()) {
        return;
    }

    gui.takeHandover(context, *found);
    kept.erase(found);
}

} // namespace haylen::ui
