#pragma once

#include "platform/web/WebSystemObserver.hpp"

namespace haylen::platform {

// Follows the color scheme of the browser through the media query `prefers-color-scheme`.
class WebTheme final : public WebSystemObserver {
  public:
    WebTheme();

    static void report(bool dark);
};

} // namespace haylen::platform
