#pragma once

#include <cstdint>
#include <optional>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "physics/BodiesService.hpp"

namespace haylen::physics2d {

class Physics2DPlugin;
class Worlds2DService;

// The provider of `haylen.physics2d.Bodies2D`, through which plugins read, move and push the bodies of the 2D worlds, such as those that the `body2d` components of nodes built.
class Bodies2DService final : public physics::BodiesService<ServiceTypes2D> {
  public:
    Bodies2DService(Physics2DPlugin& owner, Worlds2DService& service) noexcept;

  private:
    [[nodiscard]] std::optional<Body2D> findBody(std::uint64_t tree, std::uint64_t node) const override;
    [[nodiscard]] nodes2d::Node2D getNodeOf(const Body2D& body) const override;

    Physics2DPlugin& plugin;
};

} // namespace haylen::physics2d
