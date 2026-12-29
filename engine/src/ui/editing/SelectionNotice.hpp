#pragma once

#include <optional>

#include "haylen/ui/Component.hpp"

namespace haylen::text {
class Selection;
}

namespace haylen::ui {

class Context;

// Tells the listeners of a node where the selection of its text lies, once for each place that it takes.
class SelectionNotice final {
  public:
    // Reports the selection that the node shows when it differs from the one it told last. No selection, as a field has while it does not edit, forgets the last one, so the next edit tells its place again.
    void follow(Context& context, const Component& node, const text::Selection* shown);

  private:
    std::optional<Component::SelectionChanged> told;
};

} // namespace haylen::ui
