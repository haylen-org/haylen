#pragma once

#include <cstdint>
#include <optional>

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "physics/BodiesService.hpp"

namespace haylen::physics3d {

class Physics3DPlugin;
class Worlds3DService;

// The provider of `haylen.physics3d.Bodies3D`, through which plugins read, move and push the bodies of the 3D worlds, such as those that the `body3d` components of nodes built.
class Bodies3DService final : public physics::BodiesService<ServiceTypes3D> {
  public:
    Bodies3DService(Physics3DPlugin& owner, Worlds3DService& service) noexcept;

  private:
    [[nodiscard]] std::optional<physics3d::Body3D> findBody(std::uint64_t tree, std::uint64_t node) const override;
    [[nodiscard]] nodes3d::Node3D getNodeOf(const physics3d::Body3D& body) const override;

    Physics3DPlugin& plugin;
};

} // namespace haylen::physics3d
