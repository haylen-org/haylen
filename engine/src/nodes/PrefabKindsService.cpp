#include "nodes/PrefabKindsService.hpp"

#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes {

HaylenHandle PrefabKindsService::add(std::string_view assetType, PrefabKindClient kind, HaylenOwner owner) {
    if (!kind.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The kind of prefab of the asset type \"{}\" needs the object that builds its nodes.", assetType));
    }

    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    auto added = std::make_shared<ContractPrefabKind>(*engine, plugin, std::string(assetType), kind);
    core::Connection place = core::ContractError::asInvalidResult([&] { return plugin.getPrefabKinds().add(ContractPrefabKind::makeKind(added)); });
    return kinds.add({.kind = std::move(added), .place = std::move(place)}, lifetime);
}

void PrefabKindsService::remove(HaylenHandle kind) {
    kinds.remove(kind, std::format("The kind of prefab {} of the nodes", kind));
}

void PrefabKindsService::leave(const Added& added) {
    core::Connection place = added.place;
    place.disconnect();
    added.kind->end();
}

} // namespace haylen::nodes
