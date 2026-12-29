#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/PointerKind.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics2d {

// Handle to a `pointer2d` component, which `Graphics2DPlugin::getPointerType` names: its node and the nodes below it, up to those with a `pointer2d` of their own, hear the pointers that the GUIs of the screen leave and those that the app casts with `Graphics2DPlugin::point`, by what they draw or by a shape of the component, as `docs/2d/pointer.md` describes. Every method throws as `nodes::ComponentStore::locate` does once the node or its component is gone.
class Pointer2D final {
  public:
    using Kind = nodes::PointerKind;

    static constexpr std::size_t kKindCount = core::EnumNames<Kind>::kNames.size();

    // Where a drag moves: nowhere, wherever the pointer goes, or along the direction of the component.
    enum class Drag : std::uint8_t {
        None,
        View,
        Axis,
    };

    // What of the component a pointer meets: the content of what its nodes draw, a rectangle or a circle around its node, or the shape of another component of its node, such as its `body2d`.
    enum class Shape : std::uint8_t {
        Content,
        Rect,
        Circle,
        Body,
    };

    struct Event {
        Kind kind = Kind::Move;
        ui::PointerEvent::Device device = ui::PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        input::MouseButton button = input::MouseButton::Left;
        input::KeyModifiers modifiers{};

        // The node of the component or the one below it that draws what the pointer hovers over, clicked or pressed, which stays the pressed one until the release. A component with a shape of its own tells its node.
        nodes2d::Node2D node{};

        // The point of the world that the event is about: the last one that the pointer met, the grabbed point where a drag took it, or the middle of the fingers of a pinch.
        math::Vec2 point{};

        // How many clicks followed each other quickly on the component, 1 for a single one.
        int clicks = 0;

        // Whether a release, a drag or a pinch ended without the person letting go of it there, such as one that `cancel` or a node that went off ended.
        bool cancelled = false;

        // The units of the world that a drag or the middle of a pinch travelled since it started and since the last event.
        math::Vec2 travel{};
        math::Vec2 delta{};

        // How far the fingers of a pinch are apart in shares of where they started, and how far they turned in radians, clockwise on the screen as the rotation of a node.
        float scale = 1.0F;
        float rotation = 0.0F;
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Pointer2D(nodes::Component pointer);

    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Calls the slot with every event of the kind.
    core::Connection onEvent(Kind kind, core::Signal<const Event&>::Slot slot, core::Signal<const Event&>::Options options = {}) const;

    // Whether a pointer that hovers is over it, whether one presses it, and whether one drags it.
    [[nodiscard]] bool isHovered() const;
    [[nodiscard]] bool isPressed() const;
    [[nodiscard]] bool isDragging() const;

    // Ends every press, drag and pinch on it as cancelled, such as when the person presses Escape, and puts a node that the drag moved back where it started. The pointers press nothing more until they press again.
    void cancel() const;

  private:
    nodes::Component component;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Pointer2D::Drag> : EnumTable<haylen::graphics2d::Pointer2D::Drag> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"view", Value::View}, {"axis", Value::Axis}}};
};

template <> struct EnumNames<haylen::graphics2d::Pointer2D::Shape> : EnumTable<haylen::graphics2d::Pointer2D::Shape> {
    static constexpr std::array<Entry, 4> kNames{{{"content", Value::Content}, {"rect", Value::Rect}, {"circle", Value::Circle}, {"body", Value::Body}}};
};

} // namespace haylen::core
