#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation3d {

// The part of a crowd of 3D that the backend of its mesh holds. `Crowd3D` checks every value before it calls the backend, on the frame thread, and calls it only with agents that the crowd holds and filters that it added.
class CrowdBackend3D {
  public:
    virtual ~CrowdBackend3D() = default;

    // Adds a filter after the default filter 0 and returns its index, or replaces one.
    [[nodiscard]] virtual std::size_t addFilter(const NavQueryFilter3D& filter) = 0;
    virtual void setFilter(std::size_t index, const NavQueryFilter3D& filter) = 0;

    // Adds an agent to a crowd that has room for it.
    [[nodiscard]] virtual Crowd3D::AgentId addAgent(const Crowd3D::AgentOptions& options) = 0;

    // Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the backend does not read the position of the options.
    virtual void setAgent(Crowd3D::AgentId id, const Crowd3D::AgentOptions& options) = 0;
    virtual bool removeAgent(Crowd3D::AgentId id) = 0;
    [[nodiscard]] virtual bool hasAgent(Crowd3D::AgentId id) const noexcept = 0;
    [[nodiscard]] virtual const std::vector<Crowd3D::AgentId>& getAgents() const noexcept = 0;

    virtual bool setTarget(Crowd3D::AgentId id, math::Vec3 target) = 0;
    virtual void setVelocity(Crowd3D::AgentId id, math::Vec3 velocity) = 0;
    virtual void clearTarget(Crowd3D::AgentId id) = 0;
    virtual bool setPosition(Crowd3D::AgentId id, math::Vec3 position) = 0;
    virtual bool completeLink(Crowd3D::AgentId id) = 0;
    virtual void step(float deltaSeconds, core::JobSystem* jobs) = 0;

    [[nodiscard]] virtual math::Vec3 getPosition(Crowd3D::AgentId id) const = 0;
    [[nodiscard]] virtual math::Vec3 getVelocity(Crowd3D::AgentId id) const = 0;
    [[nodiscard]] virtual Crowd3D::AgentState getState(Crowd3D::AgentId id) const = 0;
    [[nodiscard]] virtual bool isPartial(Crowd3D::AgentId id) const = 0;
    [[nodiscard]] virtual std::optional<math::Vec3> getTarget(Crowd3D::AgentId id) const = 0;

    // Write three numbers for each agent in the order of `getAgents` into values that have room for them.
    virtual void readPositions(std::span<float> values) const = 0;
    virtual void readVelocities(std::span<float> values) const = 0;

    [[nodiscard]] virtual const std::vector<Crowd3D::LinkEntry>& getLinkEntries() const noexcept = 0;
    virtual void debugDraw(const debug::DebugDrawClient& target) const = 0;
};

} // namespace haylen::navigation3d
