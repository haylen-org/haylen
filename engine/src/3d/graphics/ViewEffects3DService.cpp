#include "3d/graphics/ViewEffects3DService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/ContractViewEffect3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

HaylenHandle ViewEffects3DService::add(std::string_view name, ViewEffect3DClient effect, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    auto added = std::make_shared<ContractViewEffect3D>(effect);
    try {
        core::Connection connection = renderer.addEffect(std::string(name), added, lifetime);
        return effects.add({.effect = std::move(added), .connection = std::move(connection)}, lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ViewEffects3DService::remove(HaylenHandle effect) {
    effects.remove(effect, std::format("The effect {} of 3D views", effect));
}

// A view that took the effect earlier in the frame still holds its adapter.
void ViewEffects3DService::leave(const Entry& entry) {
    core::Connection connection = entry.connection;
    connection.disconnect();
    entry.effect->close();
}

} // namespace haylen::graphics3d
