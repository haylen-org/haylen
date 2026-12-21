#include "platform/web/WebTimeZone.hpp"

#include <utility>

#include "platform/Process.hpp"

namespace haylen::platform {

WebTimeZone::WebTimeZone() : WebSystemObserver("timeZone") {}

void WebTimeZone::report(std::string zone) {
    Process::getCurrent().getSystemState().reportTimeZone(std::move(zone));
}

} // namespace haylen::platform
