#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics3d {

// Handle to a `pointer3d` component, which `Graphics3DPlugin::getPointerType` names: its node and the nodes below it, up to those with a `pointer3d` of their own, hear the pointers that the GUIs of the screen leave and those that the app casts with `RenderWorld3D::point`, by the meshes, sprites, texts and panels that they show, as `docs/3d/pointer.md` describes. Every method throws as `nodes::ComponentStore::locate` does once the node or its component is gone.
class Pointer3D final {
  public:
    // What a pointer does. The mouse, a pen that hovers and an aim enter, move and leave. Every press ends with a release and every drag and pinch that started ends, also one that is cancelled. A click is a press and a release on the same component without a move past the slop between them.
    enum class Kind : std::uint8_t {
        Enter,
        Move,
        Leave,
        Press,
        Release,
        Click,
        LongPress,
        DragStart,
        Drag,
        DragEnd,
        PinchStart,
        Pinch,
        PinchEnd,
    };

    static constexpr std::size_t kKindCount = 13;

    // Where a drag moves: nowhere, on the plane through the grabbed point that faces the ray of the press, along the direction of the component, or on the plane whose normal that direction is.
    enum class Drag : std::uint8_t {
        None,
        View,
        Axis,
        Plane,
    };

    struct Event {
        Kind kind = Kind::Move;
        ui::PointerEvent::Device device = ui::PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        input::MouseButton button = input::MouseButton::Left;
        input::KeyModifiers modifiers{};
        math::Ray3D ray{};

        // The node of the component or the one below it that shows what the pointer hovers over, clicked or pressed, which stays the pressed one until the release, and where the ray meets what the component holds, or none where the ray meets it no more and for a long press, a start or an end.
        nodes3d::Node3D node{};
        std::optional<RenderWorld3D::Hit> hit{};

        // The point of the world that the event is about: the last one that the ray met, the grabbed point where a drag took it, or the middle of the fingers of a pinch.
        math::Vec3 point{};

        // How many clicks followed each other quickly on the component, 1 for a single one.
        int clicks = 0;

        // Whether a release, a drag or a pinch ended without the person letting go of it there, such as one that `cancel` or a node that went off ended.
        bool cancelled = false;

        // The meters that a drag or the middle of a pinch travelled in the world since it started and since the last event.
        math::Vec3 travel{};
        math::Vec3 delta{};

        // How far the fingers of a pinch are apart in shares of where they started, and how far they turned in radians, counter-clockwise as the person sees them.
        float scale = 1.0F;
        float turn = 0.0F;
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Pointer3D(nodes::Component pointer);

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

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Pointer3D::Kind> : EnumTable<haylen::graphics3d::Pointer3D::Kind> {
    static constexpr std::array<Entry, haylen::graphics3d::Pointer3D::kKindCount> kNames{{
        {"enter", Value::Enter},
        {"move", Value::Move},
        {"leave", Value::Leave},
        {"press", Value::Press},
        {"release", Value::Release},
        {"click", Value::Click},
        {"longPress", Value::LongPress},
        {"dragStart", Value::DragStart},
        {"drag", Value::Drag},
        {"dragEnd", Value::DragEnd},
        {"pinchStart", Value::PinchStart},
        {"pinch", Value::Pinch},
        {"pinchEnd", Value::PinchEnd},
    }};
};

template <> struct EnumNames<haylen::graphics3d::Pointer3D::Drag> : EnumTable<haylen::graphics3d::Pointer3D::Drag> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"view", Value::View}, {"axis", Value::Axis}, {"plane", Value::Plane}}};
};

} // namespace haylen::core
