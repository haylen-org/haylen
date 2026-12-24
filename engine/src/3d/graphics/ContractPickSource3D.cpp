#include "3d/graphics/ContractPickSource3D.hpp"

#include <optional>

#include "3d/graphics/RenderWorlds3DService.hpp"

namespace haylen::graphics3d {

bool ContractPickSource3D::place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const {
    const std::optional<RenderWorlds3DService::Shown> shown = worlds.findInstance(world, instance);
    if (!shown) {
        return false;
    }

    const PickSource3DClient::Placement told = client.place(shown->instance);
    if (!told.placed) {
        return false;
    }

    placement.transform = told.transform;
    placement.parent = told.parent;
    placement.bounds = placement.bounds.transformed(shown->local);
    placement.movable = told.movable;
    return true;
}

void ContractPickSource3D::move(RenderWorld3D& world, MeshInstance3D instance, const math::Mat4& transform) const {
    const std::optional<RenderWorlds3DService::Shown> shown = worlds.findInstance(world, instance);
    if (shown) {
        client.move(shown->instance, transform);
    }
}

} // namespace haylen::graphics3d
