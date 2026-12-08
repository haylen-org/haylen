#include "haylen/ui/style/TextStyle.hpp"

namespace haylen::ui {

void TextStyle::apply(const TextStyle& over) {
    if (over.color) {
        color = over.color;
    }

    if (over.font) {
        font = over.font;
    }

    if (over.size) {
        size = over.size;
    }

    if (over.bold) {
        bold = over.bold;
    }

    if (over.italic) {
        italic = over.italic;
    }
}

} // namespace haylen::ui
