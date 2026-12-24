#include "tweens/MotionsService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "tweens/ContractMotion.hpp"

namespace haylen::tweens {

HaylenHandle MotionsService::add(std::string_view name, MotionFactoryClient factory, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    auto removal = std::make_unique<core::LifetimeSource>();
    const core::Lifetime removed = removal->getLifetime();
    std::string motionName(name);

    // clang-format off
    core::MotionRegistry::Factory make = [factory, lifetime, removed, motionName](const core::Variant& parameters) -> std::shared_ptr<core::TweenMotion::Shape> {
        if (lifetime.isEnded() || removed.isEnded()) {
            throw std::invalid_argument(std::format("There is no motion named \"{}\". Add the plugin that provides it, or add the motion first.", motionName));
        }

        const MotionClient made = factory.make(parameters);
        if (!made.isPresent()) {
            throw std::invalid_argument(std::format("The plugin that provides the motion \"{}\" made none for these parameters.", motionName));
        }

        return std::make_shared<ContractMotion>(made);
    };
    // clang-format on

    core::MotionRegistry::Id value = 0;
    try {
        value = motions.add(std::move(motionName), std::move(make), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle id = next++;
    added.emplace(id, Entry{.value = value, .owner = lifetime, .removal = std::move(removal)});
    return id;
}

void MotionsService::remove(HaylenHandle factory) {
    const auto found = added.find(factory);
    if (found == added.end() || !motions.remove(found->second.value)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The motion {} was removed or its owner ended.", factory));
    }

    added.erase(found);
}

} // namespace haylen::tweens
