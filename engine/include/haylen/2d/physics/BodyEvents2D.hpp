#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::physics2d {

// Handle to the events of a `body2d` component, which `Physics2DPlugin::getBodyType` names: what its body met in the steps of its world, seen from that body, whichever body it is by then. The slots run at the end of the step, after its bodies moved, and may change nodes, components and bodies. Every method throws as `nodes::ComponentStore::locate` does once the node or its component is gone.
class BodyEvents2D final {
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

    // The body of the component is the `first` of the contact and the normal points away from it. An event of a sensor holds only its two bodies. The node is the one of the component that built the other body, and no node for a body of another tree or one that no component built.
    struct Event {
        Kind kind = Kind::ContactBegin;
        ContactEvent2D contact{};
        nodes2d::Node2D node{};
    };

    using Signals = std::array<core::Signal<const Event&>, kKindCount>;

    // Throws `std::invalid_argument` for a component of another type.
    explicit BodyEvents2D(nodes::Component body);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Calls the slot with every event of the kind.
    core::Connection onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options = {}) const;

  private:
    nodes::Component component;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::BodyEvents2D::Kind> : EnumTable<haylen::physics2d::BodyEvents2D::Kind> {
    static constexpr std::array<Entry, haylen::physics2d::BodyEvents2D::kKindCount> kNames{{{"contactBegin", Value::ContactBegin}, {"contactEnd", Value::ContactEnd}, {"hit", Value::Hit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}}};
};

} // namespace haylen::core
