#include "tweens/InterpolatorsService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::tweens {

HaylenHandle InterpolatorsService::add(std::string_view name, InterpolatorClient interpolator, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    auto removal = std::make_unique<core::LifetimeSource>();
    const core::Lifetime removed = removal->getLifetime();
    std::string interpolatorName(name);

    // clang-format off
    core::TweenProperty::Interpolator blend = [interpolator, lifetime, removed, interpolatorName](const core::Variant& from, const core::Variant& to, float progress) {
        if (lifetime.isEnded() || removed.isEnded()) {
            throw std::logic_error(std::format("The interpolator \"{}\" was removed while a tween still blended with it. Remove an interpolator once the tweens that blend with it ended.", interpolatorName));
        }

        return interpolator.interpolate(from, to, progress);
    };
    // clang-format on

    try {
        interpolators.add(interpolatorName, std::move(blend), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle id = next++;
    added.emplace(id, Entry{.name = std::move(interpolatorName), .owner = lifetime, .removal = std::move(removal)});
    return id;
}

void InterpolatorsService::remove(HaylenHandle interpolator) {
    const auto found = added.find(interpolator);
    if (found == added.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The interpolator {} was removed or its owner ended.", interpolator));
    }

    interpolators.remove(found->second.name);
    added.erase(found);
}

} // namespace haylen::tweens
