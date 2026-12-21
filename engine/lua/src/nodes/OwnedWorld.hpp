#pragma once

#include <memory>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::lua::nodes {

// The world of a Lua owner, which the owner holds until it ends and then destroys, so the world lives whether or not a script still holds it. Blocking it changes nothing, since the scene decides when a world pauses.
class OwnedWorld final : public haylen::core::Connection::Link {
  public:
    explicit OwnedWorld(std::shared_ptr<haylen::nodes::World> owned) : world(std::move(owned)) {}

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override;
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

  private:
    std::shared_ptr<haylen::nodes::World> world;
    bool blocked = false;
};

} // namespace haylen::lua::nodes
