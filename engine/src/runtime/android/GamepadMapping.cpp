#include "runtime/android/GamepadMapping.hpp"

#include <algorithm>
#include <charconv>
#include <ranges>
#include <system_error>
#include <utility>

#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"

namespace haylen::platform::android {

GamepadMapping GamepadMapping::read(std::string_view fields) {
    GamepadMapping mapping;
    for (const auto part : std::views::split(fields, ',')) {
        const std::string_view field(part.begin(), part.end());
        const std::size_t colon = field.find(':');
        Binding binding;
        if (colon != std::string_view::npos && readTarget(field.substr(0, colon), binding) && readSource(field.substr(colon + 1), binding)) {
            mapping.bindings.push_back(binding);
        }
    }
    return mapping;
}

bool GamepadMapping::readTarget(std::string_view text, Binding& binding) {
    static constexpr std::array<std::pair<std::string_view, input::GamepadButton>, 15> kButtonNames{{
        {"a", input::GamepadButton::South},
        {"b", input::GamepadButton::East},
        {"x", input::GamepadButton::West},
        {"y", input::GamepadButton::North},
        {"leftshoulder", input::GamepadButton::LeftShoulder},
        {"rightshoulder", input::GamepadButton::RightShoulder},
        {"back", input::GamepadButton::Back},
        {"start", input::GamepadButton::Start},
        {"guide", input::GamepadButton::Guide},
        {"leftstick", input::GamepadButton::LeftStick},
        {"rightstick", input::GamepadButton::RightStick},
        {"dpup", input::GamepadButton::DpadUp},
        {"dpdown", input::GamepadButton::DpadDown},
        {"dpleft", input::GamepadButton::DpadLeft},
        {"dpright", input::GamepadButton::DpadRight},
    }};
    static constexpr std::array<std::pair<std::string_view, input::GamepadAxis>, 6> kAxisNames{{
        {"leftx", input::GamepadAxis::LeftX},
        {"lefty", input::GamepadAxis::LeftY},
        {"rightx", input::GamepadAxis::RightX},
        {"righty", input::GamepadAxis::RightY},
        {"lefttrigger", input::GamepadAxis::LeftTrigger},
        {"righttrigger", input::GamepadAxis::RightTrigger},
    }};
    const auto button = std::ranges::find(kButtonNames, text, &std::pair<std::string_view, input::GamepadButton>::first);
    if (button != kButtonNames.end()) {
        binding.target = static_cast<std::size_t>(button->second);
        return true;
    }

    const bool upper = text.starts_with('+');
    const bool lower = text.starts_with('-');
    const auto axis = std::ranges::find(kAxisNames, text.substr(upper || lower ? 1 : 0), &std::pair<std::string_view, input::GamepadAxis>::first);
    if (axis == kAxisNames.end()) {
        return false;
    }

    const bool trigger = axis->second == input::GamepadAxis::LeftTrigger || axis->second == input::GamepadAxis::RightTrigger;
    binding.toAxis = true;
    binding.target = static_cast<std::size_t>(axis->second);
    binding.targetWay = {.from = trigger || upper || lower ? 0.0F : -1.0F, .to = lower ? -1.0F : 1.0F};
    return true;
}

// A source is a button `b0`, an axis `a0`, one half of it, `+a0` or `-a0`, or the whole one turned around, `a0~`, or a direction of the hat, `h0.1`, whose bits are up, right, down and left.
bool GamepadMapping::readSource(std::string_view text, Binding& binding) {
    const bool upper = text.starts_with('+');
    const bool lower = text.starts_with('-');
    const bool turned = text.ends_with('~');
    text = text.substr(upper || lower ? 1 : 0);
    text = text.substr(0, text.size() - (turned ? 1 : 0));
    if (text.starts_with('b')) {
        return readNumber(text.substr(1), binding.source) && binding.source < kButtons;
    }

    if (text.starts_with("h0.")) {
        static constexpr std::array<std::pair<std::size_t, std::size_t>, 4> kDirections{{{1, kDpadUp}, {2, kDpadRight}, {4, kDpadDown}, {8, kDpadLeft}}};
        std::size_t bit = 0;
        const bool read = readNumber(text.substr(3), bit);
        const auto direction = std::ranges::find(kDirections, bit, &std::pair<std::size_t, std::size_t>::first);
        if (!read || direction == kDirections.end()) {
            return false;
        }

        binding.source = direction->second;
        return true;
    }

    if (!text.starts_with('a')) {
        return false;
    }

    binding.fromAxis = true;
    binding.sourceWay = {.from = upper || lower ? 0.0F : -1.0F, .to = lower ? -1.0F : 1.0F};
    if (turned) {
        std::swap(binding.sourceWay.from, binding.sourceWay.to);
    }
    return readNumber(text.substr(1), binding.source);
}

bool GamepadMapping::readNumber(std::string_view text, std::size_t& number) {
    const auto [end, failure] = std::from_chars(text.data(), text.data() + text.size(), number);
    return failure == std::errc() && end == text.data() + text.size();
}

float GamepadMapping::measure(const Binding& binding, const Report& report) {
    if (!binding.fromAxis) {
        return report.buttons.test(binding.source) ? 1.0F : 0.0F;
    }

    if (binding.source >= report.axes.size()) {
        return binding.toAxis && binding.targetWay.from < 0.0F ? 0.5F : 0.0F;
    }

    const Way& way = binding.sourceWay;
    return std::clamp((report.axes[binding.source] - way.from) / (way.to - way.from), 0.0F, 1.0F);
}

// The two halves of a stick that come from sources of their own add up, and a button that moves a whole stick leaves it in the middle while it is up.
GamepadMapping::State GamepadMapping::apply(const Report& report) const {
    State state;
    for (const Binding& binding : bindings) {
        const float way = measure(binding, report);
        if (!binding.toAxis) {
            if (way > 0.5F) {
                state.buttons.set(binding.target);
            }
            continue;
        }

        const float from = binding.fromAxis ? binding.targetWay.from : 0.0F;
        state.axes[binding.target] = std::clamp(state.axes[binding.target] + from + way * (binding.targetWay.to - from), -1.0F, 1.0F);
    }
    return state;
}

} // namespace haylen::platform::android
