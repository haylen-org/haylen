#pragma once

#include "runtime/web/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows the color scheme of the browser through the media query `prefers-color-scheme`.
class Theme final : public SystemObserver {
  public:
    Theme();

    static void report(bool dark);
};

} // namespace haylen::platform::web
