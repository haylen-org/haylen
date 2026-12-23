#include "3d/graphics/BehaviorOperations3DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ContractBehaviorOperation3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::graphics3d {

HaylenHandle BehaviorOperations3DService::add(std::string_view extension, std::string_view name, BehaviorOperation3DClient operation, HaylenOwner owner) {
    if (!operation.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The behavior operation \"{}\" needs the object that runs its nodes.", name));
    }

    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    Entry entry{.presence = std::make_shared<core::LifetimeSource>()};
    // clang-format off
    auto factory = [operation, present = entry.presence->getLifetime()](nodes3d::BehaviorSetup3D& setup) {
        return ContractBehaviorOperation3D::make(operation, present, setup);
    };
    // clang-format on
    try {
        entry.connection = operations.add(extension, name, std::move(factory), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return added.add(std::move(entry), lifetime);
}

void BehaviorOperations3DService::remove(HaylenHandle operation) {
    added.remove(operation, std::format("The behavior operation {} of glTF", operation));
}

void BehaviorOperations3DService::leave(const Entry& entry) {
    entry.presence->end();
    core::Connection connection = entry.connection;
    connection.disconnect();
}

} // namespace haylen::graphics3d
