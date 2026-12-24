#include "3d/animation/SkeletonModifiers3DService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/animation/ContractSkeletonModifier3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation3d {

HaylenHandle SkeletonModifiers3DService::add(std::string_view name, SkeletonModifier3DClient modifier, HaylenOwner owner) {
    if (!modifier.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The kind of skeleton modifier \"{}\" needs the object that makes its modifiers.", name));
    }

    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    Entry entry{.presence = std::make_shared<core::LifetimeSource>()};
    // clang-format off
    auto factory = [modifier, present = entry.presence->getLifetime()](const core::JsonReader& description) {
        return std::make_shared<ContractSkeletonModifier3D>(modifier, present, description);
    };
    // clang-format on
    try {
        entry.connection = kinds.add(std::string(name), std::move(factory), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    return added.add(std::move(entry), lifetime);
}

void SkeletonModifiers3DService::remove(HaylenHandle modifier) {
    added.remove(modifier, std::format("The kind of skeleton modifier {}", modifier));
}

void SkeletonModifiers3DService::leave(const Entry& entry) {
    entry.presence->end();
    core::Connection connection = entry.connection;
    connection.disconnect();
}

} // namespace haylen::animation3d
