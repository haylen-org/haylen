#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::navigation2d {

// Handle to an `agent2d` component, which `Navigation2DPlugin::getAgentType` names: its node walks the navigation mesh of its world in the crowd that `Navigation2DPlugin::setMesh` gave it, keeping clear of the other agents, as `docs/2d/navigation.md` describes. Every method throws as `nodes::ComponentStore::locate` does once the node or its component is gone.
class Agent2D final {
  public:
    // What an agent tells, which `onArrive` and `onLink` hear.
    enum class Event : std::uint8_t {
        Arrive,
        Link,
    };

    // The end of a walk: where the agent stands, and whether that is short of its target because no way leads there. An agent that others hold off its target arrives beside them.
    struct Arrival {
        math::Vec2 position{};
        bool partial = false;
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Agent2D(nodes::Component agent);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Sends the agent to a point of the world, which snaps to the mesh near it. Returns false, and keeps what the agent does, when no triangle is near the point. An agent that has not joined a mesh yet keeps the point and goes once it joins. Throws `std::invalid_argument` for a point that is not finite.
    bool walkTo(math::Vec2 point) const;

    // Moves the agent at a velocity, in units of the world per second, along the mesh instead of toward a target, such as by the stick of a player, until the next `walkTo` or `stop`. Throws `std::invalid_argument` for a velocity that is not finite.
    void steer(math::Vec2 velocity) const;

    // Ends the walk or the steering, and the agent slows down where it is.
    void stop() const;

    // Lets an agent that waits at the start of a link with `Manual` traversal go on from its end. Returns false for an agent that waits at none.
    [[nodiscard]] bool completeLink() const;

    // The point that `walkTo` sent the agent to, until it arrives or stops.
    [[nodiscard]] std::optional<math::Vec2> getTarget() const;
    [[nodiscard]] math::Vec2 getVelocity() const;

    // What the agent does in its crowd, `Invalid` while it has joined none.
    [[nodiscard]] Crowd2D::AgentState getState() const;

    // Whether the way to the target ends short of it, because the target is cut off from the agent.
    [[nodiscard]] bool isPartial() const;

    // The areas that the agent walks and what they cost it.
    [[nodiscard]] NavQueryFilter2D getFilter() const;
    void setFilter(const NavQueryFilter2D& filter) const;

    // The mesh that the agent walks or will join, or null while its world has none of its name.
    [[nodiscard]] std::shared_ptr<NavMesh2D> getMesh() const;

    // The crowd that the agent walks in and its id there, or null and nothing while no mesh of its name in its world is near its node or its node is off.
    [[nodiscard]] std::shared_ptr<Crowd2D> getCrowd() const;
    [[nodiscard]] std::optional<Crowd2D::AgentId> getId() const;

    // Calls the slot when the agent ends a walk, and when it reaches a link.
    core::Connection onArrive(core::Signal<const Arrival&>::Slot slot, core::Signal<const Arrival&>::Options options = {}) const;
    core::Connection onLink(core::Signal<const Crowd2D::LinkEntry&>::Slot slot, core::Signal<const Crowd2D::LinkEntry&>::Options options = {}) const;

  private:
    nodes::Component component;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation2d::Agent2D::Event> : EnumTable<haylen::navigation2d::Agent2D::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"arrive", Value::Arrive}, {"link", Value::Link}}};
};

} // namespace haylen::core
