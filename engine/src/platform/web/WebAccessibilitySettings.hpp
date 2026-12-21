#pragma once

#include <string_view>

#include "platform/web/WebSystemObserver.hpp"

namespace haylen::platform {

// Follows the accessibility preferences of the browser: its default font size, the media queries of reduced motion, contrast, transparency and forced colors, and the system colors of CSS while it forces colors.
class WebAccessibilitySettings final : public WebSystemObserver {
  public:
    WebAccessibilitySettings();

    // The forced colors are a JSON array of the eight system colors as `0xRRGGBBAA` numbers in the order of `SystemColors::Role`, or an empty text while the browser forces no colors.
    static void report(double textScale, bool reducedMotion, bool highContrast, bool reducedTransparency, std::string_view forcedColors);
};

} // namespace haylen::platform
