#include "tweens/InterpolatorsService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::tweens {

HaylenHandle InterpolatorsService::add(std::string_view name, InterpolatorClient interpolator, HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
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

    core::Connection connection;
    try {
        connection = interpolators.add(std::move(interpolatorName), std::move(blend), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle id = next++;
    added.emplace(id, Entry{.connection = std::move(connection), .owner = lifetime, .removal = std::move(removal)});
    return id;
}

void InterpolatorsService::remove(HaylenHandle interpolator) {
    const auto found = added.find(interpolator);
    if (found == added.end() || !found->second.connection.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The interpolator {} was removed or its owner ended.", interpolator));
    }

    found->second.connection.disconnect();
    added.erase(found);
}

} // namespace haylen::tweens
