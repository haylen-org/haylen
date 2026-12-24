#include "3d/graphics/PickSources3DService.hpp"

#include <format>
#include <memory>
#include <string>

#include "3d/graphics/ContractPickSource3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::graphics3d {

HaylenHandle PickSources3DService::add(std::string_view name, PickSource3DClient source, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    // clang-format off
    const core::Connection connection = core::ContractError::asInvalidResult([&] {
        return renderer.addPickSource(std::string(name), std::make_shared<ContractPickSource3D>(source, worlds), lifetime);
    });
    // clang-format on
    return sources.add(connection, lifetime);
}

void PickSources3DService::remove(HaylenHandle source) {
    sources.remove(source, std::format("The source of picks {} of 3D views", source));
}

void PickSources3DService::leave(const core::Connection& entry) {
    core::Connection connection = entry;
    connection.disconnect();
}

} // namespace haylen::graphics3d
