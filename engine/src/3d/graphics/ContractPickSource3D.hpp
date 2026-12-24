#pragma once

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

class RenderWorld3D;
class RenderWorlds3DService;

// A source of picks of a plugin that `haylen.graphics3d.PickSources3D` added, which asks the client of its object about the instances that plugins added through `haylen.graphics3d.RenderWorlds3D`, by their handles. The meshes of a model stand in the space of its one instance, whose place the plugin tells and takes.
class ContractPickSource3D final : public Renderer3D::PickSource {
  public:
    ContractPickSource3D(PickSource3DClient value, const RenderWorlds3DService& shown) noexcept : client(value), worlds(shown) {}

    bool place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const override;
    void move(RenderWorld3D& world, MeshInstance3D instance, const math::Mat4& transform) const override;

  private:
    PickSource3DClient client;
    const RenderWorlds3DService& worlds;
};

} // namespace haylen::graphics3d
