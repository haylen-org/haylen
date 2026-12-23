#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::physics3d {

// Handle to the events of a `body3d` component, which `Physics3DPlugin::getBodyType` names: what its body met in the steps of its world, seen from that body, whichever body it is by then. The slots run at the end of the step, after its bodies moved, and may change nodes, components and bodies. Every method throws as `nodes::ComponentStore::locate` does once the node or its component is gone.
class BodyEvents3D final {
  public:
    // The events of a world, which the switches of the component let its body raise. A sensor event reaches the sensor and its visitor alike.
    enum class Kind : std::uint8_t {
        ContactBegin,
        ContactEnd,
        Hit,
        SensorBegin,
        SensorEnd,
    };

    static constexpr std::size_t kKindCount = 5;

    // The body of the component is the `first` of the contact and the normal points away from it. An event of a sensor holds only its two bodies. The node is the one whose `body3d` or `vehicle3d` component built the other body, and no node for a body of another tree or one that no component built.
    struct Event {
        Kind kind = Kind::ContactBegin;
        ContactEvent3D contact{};
        nodes3d::Node3D node{};
    };

    using Signals = std::array<core::Signal<const Event&>, kKindCount>;

    // Throws `std::invalid_argument` for a component of another type.
    explicit BodyEvents3D(nodes::Component body);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Calls the slot with every event of the kind.
    core::Connection onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options = {}) const;

  private:
    nodes::Component component;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::BodyEvents3D::Kind> : EnumTable<haylen::physics3d::BodyEvents3D::Kind> {
    static constexpr std::array<Entry, haylen::physics3d::BodyEvents3D::kKindCount> kNames{{{"contactBegin", Value::ContactBegin}, {"contactEnd", Value::ContactEnd}, {"hit", Value::Hit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}}};
};

} // namespace haylen::core
