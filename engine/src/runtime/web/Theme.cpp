#include "runtime/web/Theme.hpp"

#include "haylen/platform/Theme.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::web {

Theme::Theme() : SystemObserver("theme") {}

void Theme::report(bool dark) {
    Process::getCurrent().getSystemState().reportTheme(dark ? platform::Theme::Dark : platform::Theme::Light);
}

} // namespace haylen::platform::web
