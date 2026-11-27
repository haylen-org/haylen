#include "haylen/platform/Battery.hpp"

#include <algorithm>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::platform {

const std::array<std::pair<std::string_view, Battery::State>, 5> Battery::kStateNames{{{"unknown", State::Unknown}, {"charging", State::Charging}, {"discharging", State::Discharging}, {"full", State::Full}, {"none", State::None}}};

core::Json Battery::toJson() const {
    core::Json json{{"charging", charging}, {"state", stateName(state)}};
    if (level) {
        json["level"] = core::JsonNumber::fromFloat(*level);
    }

    return json;
}

std::string_view Battery::stateName(State value) noexcept {
    return std::ranges::find(kStateNames, value, &std::pair<std::string_view, State>::second)->first;
}

std::optional<Battery::State> Battery::stateFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kStateNames, name, &std::pair<std::string_view, State>::first);
    return found != kStateNames.end() ? std::optional(found->second) : std::nullopt;
}

} // namespace haylen::platform
