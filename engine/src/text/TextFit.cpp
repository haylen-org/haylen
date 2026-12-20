#include "text/TextFit.hpp"

#include <utility>

namespace haylen::text {

// Text that fits at its size keeps it, text that does not fit even at the smallest size takes that size, and otherwise the range between the two halves until the largest size that fits is known closely.
void TextFit::layout(std::string_view text, const Style& style, const FontFamily* family, Font* font, LayoutBuilder::Workspace& workspace, Layout& laid) {
    Style fitted = style;
    if (!style.wrap) {
        fitted.maxWidth = 0.0F;
    }

    LayoutBuilder::layoutPlainText(text, fitted, family, font, workspace, laid);
    if (style.minScale >= 1.0F || fits(laid, style)) {
        return;
    }

    float low = style.size * style.minScale;
    float high = style.size;
    fitted.size = low;
    LayoutBuilder::layoutPlainText(text, fitted, family, font, workspace, laid);
    if (!fits(laid, style)) {
        return;
    }

    Layout& tried = workspace.trial;
    for (int step = 0; step < kSteps; ++step) {
        fitted.size = (low + high) * 0.5F;
        LayoutBuilder::layoutPlainText(text, fitted, family, font, workspace, tried);
        if (fits(tried, style)) {
            low = fitted.size;
            std::swap(laid, tried);
        } else {
            high = fitted.size;
        }
    }
}

bool TextFit::fits(const Layout& layout, const Style& style) noexcept {
    if (style.maxHeight > 0.0F && layout.size.y > style.maxHeight) {
        return false;
    }

    return style.wrap || style.maxWidth <= 0.0F || layout.size.x <= style.maxWidth;
}

} // namespace haylen::text
