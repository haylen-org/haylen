#include "3d/terrain/TileSources3DService.hpp"

#include <format>
#include <memory>
#include <string>
#include <utility>

#include "3d/terrain/ContractTileSource3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/terrain/TileSources3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::terrain3d {

HaylenHandle TileSources3DService::add(std::string_view name, TileSource3DClient source, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const auto contracted = std::make_shared<ContractTileSource3D>(source);
    core::Connection connection = core::ContractError::asInvalidResult([&] { return sources.add(std::string(name), contracted, lifetime); });
    return entries.add(std::move(connection), contracted->getCalls(), lifetime);
}

void TileSources3DService::remove(HaylenHandle source) {
    entries.remove(source, std::format("The source of terrain tiles {}", source));
}

} // namespace haylen::terrain3d
