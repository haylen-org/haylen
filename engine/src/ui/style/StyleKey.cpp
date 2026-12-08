#include "haylen/ui/style/StyleKey.hpp"

#include <algorithm>
#include <bit>

namespace haylen::ui {

StyleKey StyleKey::of(const InteractionState& interaction) noexcept {
    StyleKey key;
    for (std::size_t index = 0; index < InteractionState::kStateCount; ++index) {
        const auto state = static_cast<InteractionState::State>(index);
        if (interaction.has(state)) {
            key |= of(state);
        }
    }

    return key;
}

StyleKey StyleKey::forArea(float widthPoints, float heightPoints) noexcept {
    const StyleKey width = of(widthPoints < kCompactWidth ? Condition::Compact : Condition::Regular);
    return width | of(heightPoints > widthPoints ? Condition::Portrait : Condition::Landscape);
}

std::optional<StyleKey> StyleKey::parse(std::string_view names) noexcept {
    StyleKey key;
    while (true) {
        const std::size_t dot = names.find('.');
        const std::string_view name = names.substr(0, dot);
        StyleKey single;
        if (const std::optional<InteractionState::State> state = core::EnumNames<InteractionState::State>::fromName(name)) {
            single = of(*state);
        } else if (const std::optional<Condition> condition = conditionFromName(name)) {
            single = of(*condition);
        } else {
            return std::nullopt;
        }

        if (key.contains(single)) {
            return std::nullopt;
        }

        key |= single;
        if (dot == std::string_view::npos) {
            return key;
        }

        names.remove_prefix(dot + 1);
    }
}

std::optional<StyleKey::Condition> StyleKey::conditionFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kConditionNames, name, &std::pair<std::string_view, Condition>::first);
    return found != kConditionNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view StyleKey::conditionName(Condition value) noexcept {
    return std::ranges::find(kConditionNames, value, &std::pair<std::string_view, Condition>::second)->first;
}

std::string StyleKey::getName() const {
    std::string name;
    for (const auto& [conditionText, condition] : kConditionNames) {
        if (has(condition)) {
            name += name.empty() ? "" : ".";
            name += conditionText;
        }
    }

    for (const InteractionState::State state : kStateOrder) {
        if (has(state)) {
            name += name.empty() ? "" : ".";
            name += core::EnumNames<InteractionState::State>::name(state);
        }
    }

    return name;
}

std::uint64_t StyleKey::getRanks() const noexcept {
    std::uint64_t ranks = conditions;
    for (std::size_t rank = 0; rank < kStateOrder.size(); ++rank) {
        if (has(kStateOrder[rank])) {
            ranks |= std::uint64_t{1} << (kConditionCount + rank);
        }
    }

    return ranks;
}

int StyleKey::countNames() const noexcept {
    return std::popcount(states) + std::popcount(conditions);
}

// The first name where two keys differ is the lowest bit of their ranks that only one of them holds, and the key that holds it applies first, since it names an earlier condition or state.
bool StyleKey::appliesBefore(StyleKey first, StyleKey second) noexcept {
    const bool firstDisabled = first.has(InteractionState::State::Disabled);
    const bool secondDisabled = second.has(InteractionState::State::Disabled);
    if (firstDisabled != secondDisabled) {
        return secondDisabled;
    }

    const int firstCount = first.countNames();
    const int secondCount = second.countNames();
    if (firstCount != secondCount) {
        return firstCount < secondCount;
    }

    const std::uint64_t firstRanks = first.getRanks();
    const std::uint64_t different = firstRanks ^ second.getRanks();
    if (different == 0U) {
        return false;
    }

    return (firstRanks & (different & (~different + 1U))) != 0U;
}

} // namespace haylen::ui
