#include "3d/graphics/Antialiasings3DService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/ContractAntialiasing3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

HaylenHandle Antialiasings3DService::add(std::string_view name, Antialiasing3DClient method, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    auto added = std::make_shared<ContractAntialiasing3D>(method);
    try {
        core::Connection connection = renderer.addAntialiasing(std::string(name), added, lifetime);
        return methods.add({.method = std::move(added), .connection = std::move(connection)}, lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Antialiasings3DService::remove(HaylenHandle method) {
    methods.remove(method, std::format("The antialiasing {} of 3D views", method));
}

// A view that took the method earlier in the frame still holds its adapter.
void Antialiasings3DService::leave(const Entry& entry) {
    core::Connection connection = entry.connection;
    connection.disconnect();
    entry.method->close();
}

} // namespace haylen::graphics3d
