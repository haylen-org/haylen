#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {
class Noise2D;
}

namespace haylen::graphics2d {

class Renderer2D;

// 2D camera whose position is the point of the world it shows. The view covers the camera viewport, or the whole screen without one, divided by the zoom. The screen is the area the camera draws into: the visible design area for world canvases and the whole target for render target canvases, and the viewport is a rectangle in the same coordinates. A `CameraRig2D` moves the position after a target, and updating advances the shake, the flash and the smooth rotation.
class Camera2D final {
  public:
    enum class Anchor : std::uint8_t {
        // The position is the center of the view, which rotates and zooms around it.
        Center,
        // The position is the top-left corner of the view, and a rig that follows a target ignores its dead zone and drag margins.
        TopLeft,
    };

    // How the view takes the rotation of the camera.
    enum class RotationMode : std::uint8_t {
        // The view stays upright and ignores the rotation and the rotation of the shake.
        Upright,
        // The view turns to the rotation at once.
        Instant,
        // The view eases toward the rotation at the rotation smoothing speed, the short way around.
        Smooth,
    };

    math::Vec2 position{};

    // Moves the view in world units after the limits, so it can show past them.
    math::Vec2 offset{};
    Anchor anchor = Anchor::Center;
    float rotation = 0.0F;
    RotationMode rotationMode = RotationMode::Instant;
    std::optional<math::Rect2D> viewport;
    std::optional<math::Rect2D> limits;
    float rotationSmoothingSpeed = 5.0F;
    float maxShakeOffset = 24.0F;
    float maxShakeAngle = 0.05F;
    float shakeFrequency = 25.0F;
    float traumaDecay = 1.5F;
    bool pixelSnap = false;

    // Returns a camera between the two views, where 0 is the first camera and 1 the second. It takes the settings of the second camera, the zoom changes at a steady rate, and the view turns between a camera that stays upright and one that does not.
    [[nodiscard]] static Camera2D blend(const Camera2D& from, const Camera2D& to, float amount);

    [[nodiscard]] math::Vec2 getZoom() const noexcept {
        return zoom;
    }

    // Keeps each axis of the zoom between the zoom limits, and throws `std::invalid_argument` for an axis that is not a number.
    void setZoom(math::Vec2 value);
    [[nodiscard]] float getMinZoom() const noexcept {
        return minZoom;
    }
    [[nodiscard]] float getMaxZoom() const noexcept {
        return maxZoom;
    }

    // The smallest zoom is above 0 and never above the largest one. Changing a limit clamps the zoom again.
    void setMinZoom(float value);
    void setMaxZoom(float value);

    // Advances the shake, the flash and the smooth rotation.
    void update(float deltaSeconds) noexcept;

    void clampToLimits(const math::Rect2D& screen) noexcept;

    // Returns the position nearest the point that keeps the view inside the limits, and the point itself without limits. A limit smaller than the view centers the view on it.
    [[nodiscard]] math::Vec2 limitPosition(math::Vec2 point, const math::Rect2D& screen) const noexcept;

    // Puts the drawn rotation on the rotation at once, without easing.
    void resetSmoothing() noexcept;

    // Moves the view to the point at once, inside the limits, and puts the drawn rotation on the rotation.
    void snapTo(math::Vec2 point, const math::Rect2D& screen) noexcept;

    // Multiplies the zoom by the factor and keeps the world point under the screen point in place, for pinch and wheel zoom. A factor that is not a number throws `std::invalid_argument`.
    void zoomAt(float factor, math::Vec2 screenPoint, const math::Rect2D& screen);

    void addTrauma(float amount) noexcept;

    // Adds trauma that shakes the view only back and forth along the direction until it settles. Throws `std::invalid_argument` for a direction of zero length or with a component that is not finite.
    void shake(float amount, math::Vec2 direction);

    [[nodiscard]] float getTrauma() const noexcept {
        return trauma;
    }
    void setTrauma(float value) noexcept;
    [[nodiscard]] math::Vec2 getShakeOffset() const noexcept {
        return shakeOffset;
    }

    // Covers the view with the color, whose alpha fades out over the duration in seconds, such as a white flash on a hit. Every world canvas of the camera draws it over what it holds, unshaded. A new flash replaces the one that is fading.
    void flash(math::Color color, float duration) noexcept;

    // Returns the color the flash covers the view with now, transparent once it faded.
    [[nodiscard]] math::Color getFlashColor() const noexcept;
    [[nodiscard]] math::Vec2 getRenderPosition() const noexcept;

    // Returns the listener of audio that hears from the place the camera looks at, its position plus its offset at `z` 0 and without its shake, with the directions of a 2D world, so `audio.setListener` makes it hear what the view shows.
    [[nodiscard]] audio::Listener getAudioListener() const noexcept;
    [[nodiscard]] float getRenderRotation() const noexcept;
    [[nodiscard]] math::Rect2D getViewRect(const math::Rect2D& screen) const noexcept {
        return viewport.value_or(screen);
    }

    // Returns the size of the view in world units.
    [[nodiscard]] math::Vec2 getWorldViewSize(const math::Rect2D& screen) const noexcept;

    // Maps world coordinates to view coordinates, where (0, 0) is the top-left of the view and the view has the given size.
    [[nodiscard]] math::Transform2D viewTransform(math::Vec2 viewSize) const noexcept;
    [[nodiscard]] math::Vec2 worldToScreen(math::Vec2 world, const math::Rect2D& screen) const noexcept;
    [[nodiscard]] math::Vec2 screenToWorld(math::Vec2 point, const math::Rect2D& screen) const noexcept;
    [[nodiscard]] math::Rect2D visibleBounds(const math::Rect2D& screen) const noexcept;

    // Returns the ray in the world from the point at the center of the view to the point under the screen point, such as the aim of a turret in the middle of the screen toward the cursor. Its length is the distance between the two points.
    [[nodiscard]] math::Ray2D screenRay(math::Vec2 point, const math::Rect2D& screen) const noexcept;

    // Draws the view and the limits, in world coordinates with lines two units of the destination thick, so a world canvas of any camera shows them.
    void debugDraw(Renderer2D& renderer, const math::Rect2D& screen, const DrawOrder2D& order = {}) const;

  private:
    static constexpr float kDebugThickness = 2.0F;

    [[nodiscard]] static const math::Noise2D& getShakeNoise();
    [[nodiscard]] static float lerpAngle(float from, float to, float amount) noexcept;

    // Returns the rotation of the view without the shake, which is 0 for a view that stays upright.
    [[nodiscard]] float getViewRotation() const noexcept;

    // Returns the point of the view that shows the position, in view coordinates.
    [[nodiscard]] math::Vec2 getPivot(math::Vec2 viewSize) const noexcept;

    // Returns the corners of the view in world coordinates, from the top-left one clockwise.
    [[nodiscard]] std::array<math::Vec2, 4> getViewCorners(const math::Rect2D& screen) const noexcept;

    math::Vec2 zoom{1.0F, 1.0F};
    float minZoom = 0.05F;
    float maxZoom = 20.0F;
    float smoothedRotation = 0.0F;
    float trauma = 0.0F;
    math::Vec2 shakeDirection{};
    double time = 0.0;
    math::Vec2 shakeOffset{};
    float shakeAngle = 0.0F;
    math::Color flashColor = math::Color::transparent();
    float flashLength = 0.0F;
    float flashLeft = 0.0F;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Camera2D::Anchor> : EnumTable<haylen::graphics2d::Camera2D::Anchor> {
    static constexpr std::array<Entry, 2> kNames{{{"center", Value::Center}, {"topLeft", Value::TopLeft}}};
};

template <> struct EnumNames<haylen::graphics2d::Camera2D::RotationMode> : EnumTable<haylen::graphics2d::Camera2D::RotationMode> {
    static constexpr std::array<Entry, 3> kNames{{{"upright", Value::Upright}, {"instant", Value::Instant}, {"smooth", Value::Smooth}}};
};

} // namespace haylen::core
