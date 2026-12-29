#include "ui/editing/SelectionNotice.hpp"

#include "haylen/text/Selection.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

void SelectionNotice::follow(Context& context, const Component& node, const text::Selection* shown) {
    if (shown == nullptr || !node.isListening(Component::Notice::SelectionChange)) {
        told.reset();
        return;
    }

    const text::Selection::Range& range = shown->getMain();
    const Component::SelectionChanged now{.from = range.getFrom(), .to = range.getTo(), .anchor = range.anchor, .head = range.head, .carets = shown->size()};
    if (told == now) {
        return;
    }

    told = now;
    context.emit(node, now);
}

} // namespace haylen::ui
