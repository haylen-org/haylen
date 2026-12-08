#pragma once

#include <cstdint>

namespace haylen::ui {

// The small draw lists a node keeps beside its content, so what changes often draws again without recording the content: the highlight of the pointer and the press behind its parts, the selection behind the text of a field, its caret over the text, and the focus ring around the node.
enum class PaintLayer : std::uint8_t {
    Highlight,
    Selection,
    Caret,
    Focus,
};

} // namespace haylen::ui
