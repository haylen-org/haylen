#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

class GizmoView;

// A handle of a gizmo, which the person grabs to change something. The gizmo lays its handles out around its target in every frame, gives a press to the nearest handle within reach, and hands that handle the moves of the pointer, or of the keys and sticks, until the press ends. The handles that move, rotate and scale the target of a `Gizmo` are handles of this kind, and a plugin or a component adds its own through `Gizmo::addHandle`, such as a handle that drags the range of a light or the corner of a collider, drawn with the same pieces and reached by the same devices.
class GizmoHandle {
  public:
    // What a gizmo hands its handles in each call: the view, the mode, the position of the gizmo, the turn of the axes of its space and of its target, the length in the world of the size of the gizmo and of one unit of the destination at its position, and the steps of the snapping, 0 for each kind that does not snap.
    struct Context {
        const GizmoView* view = nullptr;
        GizmoMode mode = GizmoMode::Move;
        math::Vec3 origin{};
        math::Quat axes = math::Quat::identity();
        math::Quat rotation = math::Quat::identity();
        float size = 1.0F;
        float unit = 0.01F;
        float moveStep = 0.0F;
        float rotateStep = 0.0F;
        float scaleStep = 0.0F;
    };

    // How a handle draws: at rest, under the pointer or picked by the keys and gamepads, while it is held, or faded while another handle is held.
    enum class State : std::uint8_t {
        Idle,
        Hovered,
        Held,
        Dimmed,
    };

    // The colors of the axes `x`, `y` and `z`, of the handles that follow the view, and of a handle under the pointer, picked or held, and the share of its opacity that a handle keeps while another one is held.
    static constexpr std::array<math::Color, 3> kAxisColors{math::Color{0.94F, 0.27F, 0.3F, 1.0F}, math::Color{0.47F, 0.82F, 0.24F, 1.0F}, math::Color{0.24F, 0.52F, 0.98F, 1.0F}};
    static constexpr math::Color kViewColor{0.92F, 0.93F, 0.95F, 1.0F};
    static constexpr math::Color kHighlightColor{1.0F, 0.84F, 0.2F, 1.0F};
    static constexpr float kDimmedOpacity = 0.2F;

    GizmoHandle() = default;
    GizmoHandle(const GizmoHandle&) = delete;
    GizmoHandle& operator=(const GizmoHandle&) = delete;
    virtual ~GizmoHandle() = default;

    // The name of the handle, which no other handle of its gizmo takes, such as `moveX` or `lightRange`.
    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // How much the handle shows, from 0 to 1, where 0 hides it and takes it out of reach, such as in a mode it does not belong to or along an axis that points at the eye.
    [[nodiscard]] virtual float getOpacity(const Context& context) const = 0;

    // The distance in units of the destination from a ray to what the handle shows, 0 where the ray goes through it, or nothing where the view does not show it. The functions of `GizmoDrag` measure it for segments, points and rings.
    [[nodiscard]] virtual std::optional<float> getDistance(const Context& context, const math::Ray3D& ray) const = 0;

    // The point of the destination where the keys and the sticks grab the handle, from which they move it as a pointer would, or nothing where the view does not show it.
    [[nodiscard]] virtual std::optional<math::Vec2> getGrabPoint(const Context& context) const = 0;

    // Starts a drag with a ray, of a pointer or, when it is steered, of the keys and sticks through the grab point.
    virtual void begin(const Context& context, const math::Ray3D& ray, bool steered) = 0;

    // Follows the drag to a ray, and returns whether what the handle changes changed.
    virtual bool drag(const Context& context, const math::Ray3D& ray) = 0;
    virtual void end() = 0;

    // Adds the pieces that the handle shows in the state at the opacity.
    virtual void draw(const Context& context, State state, float opacity, std::vector<GizmoPiece>& pieces) const = 0;

    // The color of a handle of the color in the state at the opacity: the highlight while it is hovered or held, and a share of its opacity while it is dimmed.
    [[nodiscard]] static math::Color shade(math::Color color, State state, float opacity) noexcept {
        switch (state) {
        case State::Hovered:
        case State::Held:
            return kHighlightColor.withAlpha(kHighlightColor.a * opacity);
        case State::Dimmed:
            return color.withAlpha(color.a * opacity * kDimmedOpacity);
        case State::Idle:
            break;
        }

        return color.withAlpha(color.a * opacity);
    }
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GizmoHandle::State> {
    using Value = haylen::graphics::GizmoHandle::State;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"idle", Value::Idle}, {"hovered", Value::Hovered}, {"held", Value::Held}, {"dimmed", Value::Dimmed}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
