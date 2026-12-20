#pragma once

#include <string_view>

#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "text/LayoutBuilder.hpp"

namespace haylen::text {

// Lays plain text out in its style, at the largest size that fits the block in its box when the minimum scale of the style is below 1, as `Style` describes.
class TextFit final {
  public:
    // Lays the text out into the layout with the family, or with the lone font when there is no family, trying sizes in the layout the workspace keeps for them.
    static void layout(std::string_view text, const Style& style, const FontFamily* family, Font* font, LayoutBuilder::Workspace& workspace, Layout& laid);

  private:
    // The halvings of the range between the smallest size and the size, which settle the size that fits within a fraction of a unit.
    static constexpr int kSteps = 8;

    [[nodiscard]] static bool fits(const Layout& layout, const Style& style) noexcept;
};

} // namespace haylen::text
