#include "assets/TypesService.hpp"

#include <format>
#include <stdexcept>

#include "assets/ContractType.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::assets {

// A type that leaves disconnects from the manager, so no load finds its name or its extensions anymore.
TypesService::TypesService(Manager& manager, const core::LifetimesService& owners) : assets(manager), lifetimes(owners), entries([](const core::Connection& added) { core::Connection(added).disconnect(); }) {}

HaylenHandle TypesService::add(TypeClient type, HaylenOwner owner) {
    if (!type.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An asset type needs the object that loads its assets.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    core::Connection added;
    try {
        const ContractType contracted(type);
        added = assets.addType(contracted.describe(), {});
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    return entries.add(added, lifetime);
}

void TypesService::remove(HaylenHandle type) {
    entries.remove(type, std::format("The asset type {}", type));
}

} // namespace haylen::assets
