#include "tweens/MotionsService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "tweens/ContractMotion.hpp"

namespace haylen::tweens {

HaylenHandle MotionsService::add(std::string_view name, MotionFactoryClient factory, HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    auto removal = std::make_unique<core::LifetimeSource>();
    const core::Lifetime removed = removal->getLifetime();
    std::string motionName(name);

    // clang-format off
    core::MotionRegistry::Factory make = [factory, lifetime, removed, motionName](const core::Variant& parameters) -> std::shared_ptr<core::TweenMotion::Shape> {
        if (lifetime.isEnded() || removed.isEnded()) {
            throw std::invalid_argument(std::format("There is no motion named \"{}\". Add the plugin that provides it, or add the motion first.", motionName));
        }

        return std::make_shared<ContractMotion>(factory.make(parameters));
    };
    // clang-format on

    core::Connection connection;
    try {
        connection = motions.add(std::move(motionName), std::move(make), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle id = next++;
    added.emplace(id, Entry{.connection = std::move(connection), .owner = lifetime, .removal = std::move(removal)});
    return id;
}

void MotionsService::remove(HaylenHandle factory) {
    const auto found = added.find(factory);
    if (found == added.end() || !found->second.connection.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The motion {} was removed or its owner ended.", factory));
    }

    found->second.connection.disconnect();
    added.erase(found);
}

} // namespace haylen::tweens
