#include "3d/physics/Shapes3DService.hpp"

#include <format>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/LentShape3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

std::shared_ptr<const CollisionShape3D> Shapes3DService::require(HaylenHandle shape) const {
    const std::shared_ptr<const CollisionShape3D>* found = shapes.find(shape);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 3D shape {} was released or its owner ended.", shape));
    }

    return *found;
}

HaylenHandle Shapes3DService::create(HaylenOwner owner, const Backend3DClient::ShapeSettings& options) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    return shapes.add(physics::WorldCalls::run([&] { return plugin.createShape(ContractTypes3D::fromContract(options)); }), lifetime);
}

Shape3DClient Shapes3DService::lend(HaylenHandle shape) {
    return LentShape3D::lend(require(shape));
}

void Shapes3DService::release(HaylenHandle shape) {
    shapes.remove(shape, std::format("The 3D shape {}", shape));
}

} // namespace haylen::physics3d
