#include "platform/web/WebTheme.hpp"

#include "haylen/platform/Theme.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

WebTheme::WebTheme() : WebSystemObserver("theme") {}

void WebTheme::report(bool dark) {
    Process::getCurrent().getSystemState().reportTheme(dark ? Theme::Dark : Theme::Light);
}

} // namespace haylen::platform
