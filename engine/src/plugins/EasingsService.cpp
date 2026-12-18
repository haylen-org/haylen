#include "plugins/EasingsService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::plugins {

HaylenHandle EasingsService::add(std::string_view name, tweens::EasingClient easing, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    auto removal = std::make_unique<core::LifetimeSource>();
    const core::Lifetime removed = removal->getLifetime();
    std::string curveName(name);

    // clang-format off
    math::EasingCurve curve = math::EasingCurve::custom([easing, lifetime, removed, curveName](float progress) {
        return apply(easing, lifetime, removed, curveName, progress);
    });
    // clang-format on

    try {
        easings.add(curveName, std::move(curve), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle id = next++;
    added.emplace(id, Entry{.name = std::move(curveName), .owner = lifetime, .removal = std::move(removal)});
    return id;
}

void EasingsService::remove(HaylenHandle easing) {
    const auto found = added.find(easing);
    if (found == added.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The easing curve {} was removed or its owner ended.", easing));
    }

    easings.remove(found->second.name);
    added.erase(found);
}

float EasingsService::apply(const tweens::EasingClient& easing, const core::Lifetime& owner, const core::Lifetime& removal, const std::string& name, float progress) {
    if (owner.isEnded() || removal.isEnded()) {
        throw std::logic_error(std::format("The easing curve \"{}\" was removed while a tween still eased with it. Remove a curve once the tweens that ease with it ended.", name));
    }

    return easing.apply(progress);
}

} // namespace haylen::plugins
