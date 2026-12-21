#include "runtime/web/TimeZone.hpp"

#include <utility>

#include "runtime/Process.hpp"

namespace haylen::platform::web {

TimeZone::TimeZone() : SystemObserver("timeZone") {}

void TimeZone::report(std::string zone) {
    Process::getCurrent().getSystemState().reportTimeZone(std::move(zone));
}

} // namespace haylen::platform::web
