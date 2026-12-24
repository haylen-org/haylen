#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/3d/nodes/Path3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::nodes3d {

// Handle to a `pathFollower3d` component, which moves its node along a path, such as a train on its track, a platform that goes to and fro or a guard on patrol, as `docs/3d/paths.md` describes. Every method throws as `nodes::Component` does for a component that is gone.
class PathFollower3D final {
  public:
    // How the node turns with the path: not at all, around the up of the path alone, as a character that walks a slope upright does, along the direction of travel with its up kept, or wholly, with the tilts of the path too.
    enum class Turning : std::uint8_t {
        None,
        Yaw,
        Direction,
        Full,
    };

    // What a follower tells, which `onComplete` and `onLoop` hear.
    enum class Event : std::uint8_t {
        Complete,
        Loop,
    };

    // The end of a walk or of a pass: the distance along the path where the node stands, and how many times the step went around the path, which is 0 for the end of a walk.
    struct Passage {
        float distance = 0.0F;
        int passes = 0;
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit PathFollower3D(nodes::Component follower);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // The path that the node travels, or nothing while no node has it.
    [[nodiscard]] std::optional<Path3D> getPath() const;

    // Calls the slot when a node of `Loop::Once` reaches the end that it moves toward, and when a node of another mode starts its path over.
    core::Connection onComplete(core::Signal<const Passage&>::Slot slot, core::Signal<const Passage&>::Options options = {}) const;
    core::Connection onLoop(core::Signal<const Passage&>::Slot slot, core::Signal<const Passage&>::Options options = {}) const;

  private:
    nodes::Component component;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::PathFollower3D::Turning> : EnumTable<haylen::nodes3d::PathFollower3D::Turning> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"yaw", Value::Yaw}, {"direction", Value::Direction}, {"full", Value::Full}}};
};

template <> struct EnumNames<haylen::nodes3d::PathFollower3D::Event> : EnumTable<haylen::nodes3d::PathFollower3D::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"complete", Value::Complete}, {"loop", Value::Loop}}};
};

} // namespace haylen::core
