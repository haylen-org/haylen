#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoHandle.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

// A handle that drags a point of the world, the handle that a plugin, a component or a script adds to a gizmo for what it edits besides the transform, such as the range of a light, the end of a joint or the corner of a collider. It shows as a dot, with a line from its anchor when it has one, and moves on the plane through it that faces the eye, along a direction or on the plane of a normal. The app reads the point after a frame whose update reports a change and writes it back when what it edits moves.
class GizmoPointHandle final : public GizmoHandle {
  public:
    // Where the point moves: on the plane through it that faces the eye, along the direction, or on the plane through it whose normal is the direction.
    enum class Constraint : std::uint8_t {
        View,
        Axis,
        Plane,
    };

    // The radius of the dot and of the line in units of the destination.
    static constexpr float kLineRadius = 1.25F;

    // The name, which no other handle of the gizmo takes, the point, the anchor of its line, how it moves and its direction, the color, the modes of the gizmo it shows in and the radius of its dot in units of the destination.
    struct Options {
        std::string name{};
        math::Vec3 point{};
        std::optional<math::Vec3> anchor{};
        Constraint constraint = Constraint::View;
        math::Vec3 direction = math::Vec3::up();
        math::Color color = kViewColor;
        Gizmo::Modes modes{};
        float radius = 7.0F;

        // Throws `std::invalid_argument` for an empty name, a point, an anchor or a direction that is not finite, a direction of length 0, no mode or a radius that is not a finite number above 0.
        void check() const;
    };

    // Throws as `Options::check` does.
    explicit GizmoPointHandle(const Options& options);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    [[nodiscard]] math::Vec3 getPoint() const noexcept {
        return options.point;
    }

    // Throws `std::invalid_argument` for a point that is not finite.
    void setPoint(math::Vec3 value);

    [[nodiscard]] const std::optional<math::Vec3>& getAnchor() const noexcept {
        return options.anchor;
    }

    // Throws `std::invalid_argument` for an anchor that is not finite.
    void setAnchor(const std::optional<math::Vec3>& value);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return options.name;
    }
    [[nodiscard]] float getOpacity(const Context& context) const override;
    [[nodiscard]] std::optional<float> getDistance(const Context& context, const math::Ray3D& ray) const override;
    [[nodiscard]] std::optional<math::Vec2> getGrabPoint(const Context& context) const override;
    void begin(const Context& context, const math::Ray3D& ray, bool steered) override;
    bool drag(const Context& context, const math::Ray3D& ray) override;
    void end() override;
    void draw(const Context& context, State state, float opacity, std::vector<GizmoPiece>& pieces) const override;

  private:
    [[nodiscard]] bool isShown(GizmoMode mode) const noexcept;

    Options options;
    math::Vec3 startPoint{};
    math::Vec3 startNormal{};
    math::Ray3D startRay{};
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GizmoPointHandle::Constraint> {
    using Value = haylen::graphics::GizmoPointHandle::Constraint;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"view", Value::View}, {"axis", Value::Axis}, {"plane", Value::Plane}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
