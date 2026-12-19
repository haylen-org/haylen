#include "haylen/platform/Battery.hpp"

#include <algorithm>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::platform {

core::Json Battery::toJson() const {
    core::Json json{{"charging", charging}, {"state", core::EnumNames<State>::name(state)}};
    if (level) {
        json["level"] = core::JsonNumber::fromFloat(*level);
    }

    return json;
}

} // namespace haylen::platform
