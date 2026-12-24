#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// Moves a camera after a target. Every kind of rig follows through the dead zone, the drag margins, the look-ahead, the smoothing and the limits of the camera, and its kind says what it follows. The rig keeps a reference to the camera, which outlives it, and a copy of a rig moves the same camera.
class CameraRig2D final {
  public:
    enum class Kind : std::uint8_t {
        // Follows the target, or the middle of several targets with a zoom that fits them all.
        Follow,
        // Follows the target and gives the camera the limits, zoom and offset of the zone the target is in, such as a room that holds the view, an arena that zooms out or a corridor that looks ahead, and eases into a zone it enters.
        Zones,
        // Follows the point of the rail nearest the target, such as the track of a side-scrolling level or a cutscene.
        Rail,
    };

    struct Zone {
        std::string name;
        math::Rect2D area{};

        // The limits of the camera inside the zone, its area when absent.
        std::optional<math::Rect2D> limits{};
        std::optional<math::Vec2> zoom{};
        math::Vec2 offset{};

        // A zone of higher priority wins where zones overlap, and between equal ones the zone the target is in already stays.
        int priority = 0;
    };

    // The limits and zoom a zones rig gives the camera outside every zone, and the seconds it takes to ease into a zone.
    struct ZoneDefaults {
        std::optional<math::Rect2D> limits{};
        math::Vec2 zoom{1.0F, 1.0F};
        float blendTime = 0.5F;
    };

    // How the view moves toward its goal, and the zoom of a framing with it.
    enum class Smoothing : std::uint8_t {
        // The view jumps to the goal.
        Off,
        // The view eases toward the goal at the smoothing speed and stops at the limits of the camera.
        Position,
        // The view eases toward the goal at the smoothing speed and eases into the limits of the camera too.
        PositionAndLimits,
    };

    Smoothing smoothing = Smoothing::Off;
    float smoothingSpeed = 5.0F;

    // Size in world units of the box around the view center where the target moves without moving the view.
    math::Vec2 deadZone{};
    bool dragHorizontal = false;
    bool dragVertical = false;

    // How far the target moves away from the view center on each side before the view follows, in fractions of half the view.
    math::Insets dragMargins = math::Insets::uniform(0.2F);

    // Where the target rests on an axis that does not drag, from -1 on the right or bottom margin to 1 on the left or top margin.
    math::Vec2 dragOffset{};

    // Seconds of target velocity the view leads by, up to the largest distance in world units, eased at the speed.
    float lookAheadTime = 0.0F;
    float maxLookAhead = 200.0F;
    float lookAheadSmoothingSpeed = 4.0F;

    CameraRig2D(Kind value, Camera2D& rigCamera) noexcept : kind(value), camera(&rigCamera) {}

    [[nodiscard]] Kind getKind() const noexcept {
        return kind;
    }
    [[nodiscard]] Camera2D& getCamera() const noexcept {
        return *camera;
    }

    // Moves the camera after the target. A zones rig first picks the zone of the target and eases the limits, zoom and offset of the camera toward it, where limits ease between two zones that have them and arrive at once from outside every zone, where the smoothing `PositionAndLimits` eases the view. A rail rig follows the point of its rail nearest the target.
    void update(math::Vec2 target, float deltaSeconds, const math::Rect2D& screen);

    // Follows the middle of the points and zooms the camera until they fit inside the view with the padding in world units, within its zoom limits. The zoom eases like the position unless the smoothing is off. Throws `std::invalid_argument` without points and `std::logic_error` on a rig that is not a follow rig.
    void frame(std::span<const math::Vec2> points, float padding, float deltaSeconds, const math::Rect2D& screen);

    // Moves the view to the point at once and follows on from there.
    void snapTo(math::Vec2 point, const math::Rect2D& screen) noexcept;

    // Puts the view where following wants it now, without easing the position or the rotation of the camera.
    void resetSmoothing(const math::Rect2D& screen) noexcept;

    // Recenters following on the last target, as if the target had just been reached, and lets the smoothing ease the view there.
    void align(const math::Rect2D& screen) noexcept;

    // Draws the area where the target moves without moving the view and a cross on the target, in world coordinates with lines two units of the destination thick, so a world canvas of any camera shows them.
    void drawDebug(Renderer2D& renderer, const math::Rect2D& screen, const DrawOrder2D& order = {}) const;

    // Adds a zone to a zones rig, in place of the zone of the same name. Throws `std::invalid_argument` for a zone without a name or an area and `std::logic_error` on a rig that is not a zones rig.
    void addZone(Zone zone);
    void removeZone(std::string_view name) noexcept;
    void clearZones() noexcept;

    // Returns the zone the target is in, or nothing outside every zone.
    [[nodiscard]] const Zone* getZone() const noexcept;
    [[nodiscard]] std::span<const Zone> getZones() const noexcept {
        return zones;
    }
    [[nodiscard]] const ZoneDefaults& getZoneDefaults() const noexcept {
        return zoneDefaults;
    }

    // Throws `std::invalid_argument` for a negative blend time or a zoom that is not positive and `std::logic_error` on a rig that is not a zones rig.
    void setZoneDefaults(const ZoneDefaults& value);

    // Sets the points of the rail of a rail rig. Throws `std::invalid_argument` for fewer than two points and `std::logic_error` on a rig that is not a rail rig.
    void setRail(std::vector<math::Vec2> points);
    [[nodiscard]] std::span<const math::Vec2> getRail() const noexcept {
        return rail;
    }

    // Returns the point of the rail nearest to the point, or the point itself on a rig without a rail.
    [[nodiscard]] math::Vec2 project(math::Vec2 point) const noexcept;

  private:
    static constexpr float kDebugThickness = 2.0F;

    // What the camera holds in a zone or outside every zone.
    struct Framing {
        std::optional<math::Rect2D> limits{};
        math::Vec2 zoom{1.0F, 1.0F};
        math::Vec2 offset{};
    };

    [[nodiscard]] static Framing mix(const Framing& start, const Framing& end, float amount);
    [[nodiscard]] Framing framingOf(const Zone* zone) const;
    [[nodiscard]] std::optional<std::size_t> pick(math::Vec2 target) const noexcept;
    void requireKind(Kind wanted, const char* refusal) const;
    void frameZone(math::Vec2 target, float deltaSeconds);

    // Moves the camera toward the target with the dead zone, the drag margins, the look-ahead, the smoothing and the limits.
    void follow(math::Vec2 target, float deltaSeconds, const math::Rect2D& screen) noexcept;

    // Returns how far in world units the goal may trail the target on each side before it moves.
    [[nodiscard]] math::Insets getSlack(math::Vec2 worldView) const noexcept;

    // Returns where the goal rests for a target on the axes that do not drag.
    [[nodiscard]] math::Vec2 getRestingPoint(math::Vec2 target, math::Vec2 worldView) const noexcept;
    void moveGoal(math::Vec2 target, math::Vec2 worldView) noexcept;

    Kind kind;
    Camera2D* camera;

    // The goal is where the view heads before smoothing and limits, and the lead is how far the look-ahead puts it ahead of the last target.
    math::Vec2 goal{};
    math::Vec2 lastTarget{};
    math::Vec2 lead{};
    bool following = false;

    ZoneDefaults zoneDefaults;
    std::vector<Zone> zones;
    std::optional<std::string> current;

    // The framing the camera has now, the one it eased from when the zone changed, and how far the easing has come, from 0 to 1.
    Framing applied;
    Framing from;
    float progress = 1.0F;
    bool started = false;

    std::vector<math::Vec2> rail;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::CameraRig2D::Kind> : EnumTable<haylen::graphics2d::CameraRig2D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"follow", Value::Follow}, {"zones", Value::Zones}, {"rail", Value::Rail}}};
};

template <> struct EnumNames<haylen::graphics2d::CameraRig2D::Smoothing> : EnumTable<haylen::graphics2d::CameraRig2D::Smoothing> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"position", Value::Position}, {"positionAndLimits", Value::PositionAndLimits}}};
};

} // namespace haylen::core
