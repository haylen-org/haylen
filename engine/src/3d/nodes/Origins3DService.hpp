#pragma once

#include <cstdint>
#include <memory>

#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/nodes/Origins3DProvider.hpp"

namespace haylen::nodes {
class NodesPlugin;
}

namespace haylen::nodes3d {

class NodeTree3D;

// The provider of `haylen.nodes.Origins3D`, which reaches the trees of the worlds of the nodes plugin by their keys and publishes the moves of their origins as the event `OriginShifted`.
class Origins3DService final : public nodes::Origins3DProvider {
  public:
    explicit Origins3DService(nodes::NodesPlugin& owner) noexcept : plugin(owner) {}

    // Registers the event, once the plugin starts.
    void start(const core::TypesClient& types, const core::EventsClient& target);

    // Publishes every move of the origin of the tree of the world with the number, after the parts of the engine that hold positions of the tree moved.
    void watch(NodeTree3D& tree, std::uint32_t world);

    [[nodiscard]] math::DVec3 getOrigin(std::uint64_t tree) override;
    void shift(std::uint64_t tree, math::DVec3 offset) override;
    void follow(std::uint64_t tree, std::uint64_t node, float distance, float step) override;
    void unfollow(std::uint64_t tree) override;

  private:
    // Returns the tree with the key, or throws `core::ContractError` with the result `notFound`.
    [[nodiscard]] std::shared_ptr<NodeTree3D> require(std::uint64_t tree) const;

    nodes::NodesPlugin& plugin;
    core::EventsClient events;
    std::uint32_t shiftedType = 0;
};

} // namespace haylen::nodes3d
