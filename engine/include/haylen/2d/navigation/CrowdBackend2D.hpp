#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation2d {

// The part of a crowd of 2D that the backend of its mesh holds. `Crowd2D` checks every value before it calls the backend, on the frame thread, and calls it only with agents that the crowd holds and filters that it added.
class CrowdBackend2D {
  public:
    virtual ~CrowdBackend2D() = default;

    // Adds a filter after the default filter 0 and returns its index, or replaces one.
    [[nodiscard]] virtual std::size_t addFilter(const NavQueryFilter2D& filter) = 0;
    virtual void setFilter(std::size_t index, const NavQueryFilter2D& filter) = 0;

    // Adds an agent to a crowd that has room for it.
    [[nodiscard]] virtual Crowd2D::AgentId addAgent(const Crowd2D::AgentOptions& options) = 0;

    // Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the backend does not read the position of the options.
    virtual void setAgent(Crowd2D::AgentId id, const Crowd2D::AgentOptions& options) = 0;
    virtual bool removeAgent(Crowd2D::AgentId id) = 0;
    [[nodiscard]] virtual bool hasAgent(Crowd2D::AgentId id) const noexcept = 0;
    [[nodiscard]] virtual const std::vector<Crowd2D::AgentId>& getAgents() const noexcept = 0;

    virtual bool setTarget(Crowd2D::AgentId id, math::Vec2 target) = 0;
    virtual void setVelocity(Crowd2D::AgentId id, math::Vec2 velocity) = 0;
    virtual void clearTarget(Crowd2D::AgentId id) = 0;
    virtual bool setPosition(Crowd2D::AgentId id, math::Vec2 position) = 0;
    virtual bool completeLink(Crowd2D::AgentId id) = 0;
    virtual void step(float deltaSeconds, core::JobSystem* jobs) = 0;

    [[nodiscard]] virtual math::Vec2 getPosition(Crowd2D::AgentId id) const = 0;
    [[nodiscard]] virtual math::Vec2 getVelocity(Crowd2D::AgentId id) const = 0;
    [[nodiscard]] virtual Crowd2D::AgentState getState(Crowd2D::AgentId id) const = 0;
    [[nodiscard]] virtual bool isPartial(Crowd2D::AgentId id) const = 0;
    [[nodiscard]] virtual std::optional<math::Vec2> getTarget(Crowd2D::AgentId id) const = 0;

    // Write two numbers for each agent in the order of `getAgents` into values that have room for them.
    virtual void readPositions(std::span<float> values) const = 0;
    virtual void readVelocities(std::span<float> values) const = 0;

    [[nodiscard]] virtual const std::vector<Crowd2D::LinkEntry>& getLinkEntries() const noexcept = 0;
    virtual void debugDraw(const debug::DebugDrawClient& target) const = 0;
};

} // namespace haylen::navigation2d
