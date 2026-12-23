#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/3d/graphics/CameraShake3D.hpp"
#include "haylen/3d/graphics/CameraTransition3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Ray3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs the `CameraControl3D`, `CameraShake3D` and `CameraTransition3D` classes of `haylen.graphics3d`. A control moves the camera it was made for at every `update`, from the mouse, touch, keyboard and gamepad or from the input the app hands it, and keeps that camera and the object it follows in its user value.
class CameraControl3DBinding final {
  public:
    enum class Kind : std::uint8_t {
        Orbit,
        Fly,
        Follow,
        Rail,
        Plugin,
    };

    // The control of a Lua value, its kind, how it reads the devices, and the state and stack index of the control while its `update` runs, which the probe of a follow control calls into.
    struct Control3D {
        Kind kind = Kind::Orbit;
        std::unique_ptr<haylen::graphics3d::CameraControl3D> control{};
        haylen::graphics3d::CameraControl3D::ReadOptions read{};
        lua_State* updating = nullptr;
        int index = 0;
    };

    static void install(lua_State* L);

    // Create the controls with `newOrbitControl(camera[, options])`, `newFlyControl(camera[, options])`, `newFollowControl(camera[, options])` and `newRailControl(camera, rail[, options])`.
    static int createOrbit(lua_State* L);
    static int createFly(lua_State* L);
    static int createFollow(lua_State* L);
    static int createRail(lua_State* L);

    // Creates a control of a kind that a plugin adds with `newCameraControl(name, camera[, options])`, whose options reach the kind as they are besides the ones that every control takes.
    static int createNamed(lua_State* L);

    // Reads the value on top of the stack as a setting of the kind of a plugin, which receives its settings as JSON text, and leaves the value there.
    [[nodiscard]] static haylen::core::Json readSetting(lua_State* L, std::string_view option);

    // Creates a shake with `newCameraShake([options])`.
    static int createShake(lua_State* L);

    // Creates a transition from the camera as it is now with `newCameraTransition(camera[, options])`.
    static int createTransition(lua_State* L);

    // Returns the distance at which the camera frames the sphere with `framingDistance(camera, sphere, aspect[, padding])`.
    static int framingDistance(lua_State* L);

    // Returns where the camera stands to frame the box in an area of the view with `framing(camera, box, aspect[, {area, padding}])`.
    static int framing(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kFramingFields{"area", "padding"};
    static constexpr std::array<std::string_view, 5> kReadFields{"gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view"};
    static constexpr std::array<std::string_view, 21> kOrbitFields{"mode", "target", "targetBounds", "follow", "distance", "minDistance", "maxDistance", "minPitch", "maxPitch", "rotateSpeed", "panSpeed", "moveSpeed", "zoomSpeed", "fastFactor", "smoothing", "inertia", "gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view"};
    static constexpr std::array<std::string_view, 17> kFlyFields{"mode", "speed", "bobHeight", "bobSway", "stepLength", "fastFactor", "rotateSpeed", "minPitch", "maxPitch", "zoomSpeed", "smoothing", "gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view", "rollSpeed"};
    static constexpr std::array<std::string_view, 20> kFollowFields{"target", "follow", "pivot", "distance", "minDistance", "maxDistance", "minPitch", "maxPitch", "rotateSpeed", "zoomSpeed", "margin", "followSmoothing", "turnSmoothing", "armSmoothing", "probe", "gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view"};
    static constexpr std::array<std::string_view, 7> kNamedFields{"target", "follow", "gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view"};
    static constexpr std::array<std::string_view, 10> kRailFields{"distance", "speed", "target", "follow", "smoothing", "gamepad", "rotateWithoutButton", "stickSpeed", "triggerZoom", "view"};
    static constexpr std::array<std::string_view, 9> kInputFields{"rotate", "pan", "zoom", "move", "fast", "reducedMotion", "roll", "focus", "aspect"};
    static constexpr std::array<std::string_view, 5> kShakeFields{"maxAngles", "maxOffset", "decay", "frequency", "seed"};
    static constexpr std::array<std::string_view, 1> kApplyShakeFields{"reducedMotion"};
    static constexpr std::array<std::string_view, 2> kTransitionFields{"duration", "easing"};

    [[nodiscard]] static haylen::graphics3d::CameraControl3D::ReadOptions readRead(const std::optional<lua::Options>& fields);

    // Pushes the control, keeps the camera at the index and the object to follow of the options in its user value and attaches it to the camera.
    static Control3D& push(lua_State* L, Kind kind, int camera, int options, const std::optional<lua::Options>& fields);
    [[nodiscard]] static Control3D& check(lua_State* L);
    [[nodiscard]] static std::optional<float> probe(const Control3D& control, const haylen::math::Ray3D& ray);
    [[nodiscard]] static haylen::graphics3d::CameraControl3D::Input readInput(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::CameraControl3D::Input readDevices(lua_State* L, const haylen::graphics3d::CameraControl3D::ReadOptions& options, float deltaTime);

    static int update(lua_State* L);
    static int attach(lua_State* L);

    // Moves the control and its camera to an origin moved by the offset with `shiftOrigin(offset)`.
    static int shiftOrigin(lua_State* L);
    static int getTarget(lua_State* L);
    static int setTarget(lua_State* L);

    // Eases an orbit control to look at its target from the side that a direction points to with `lookFrom(direction)`, such as the axis that a view gizmo picks.
    static int lookFrom(lua_State* L);

    // Eases an orbit control to frame a box in an area of the view with `frame(box, aspect[, {area, padding}])`.
    static int frame(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::CameraControl3D::FramingOptions readFraming(lua_State* L, int index);
    static void assignTarget(lua_State* L, Control3D& control, int value);
    static int getFollow(lua_State* L);
    static int setFollow(lua_State* L);
    static int getTargetBounds(lua_State* L);
    static int setTargetBounds(lua_State* L);
    static int getDistance(lua_State* L);
    static int setDistance(lua_State* L);
    static int getArmLength(lua_State* L);
    static int getSpeed(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getView(lua_State* L);
    static int setView(lua_State* L);
    static int getCamera(lua_State* L);

    static int addTrauma(lua_State* L);
    static int getTrauma(lua_State* L);
    static int setTrauma(lua_State* L);
    static int applyShake(lua_State* L);
    static int applyTransition(lua_State* L);
    static int getFinished(lua_State* L);
    static int getProgress(lua_State* L);
};

} // namespace haylen::lua::graphics3d

namespace haylen::lua {

template <> struct Type<haylen::lua::graphics3d::CameraControl3DBinding::Control3D> {
    static constexpr const char* kName = "haylen.CameraControl3D";
    using Storage = haylen::lua::graphics3d::CameraControl3DBinding::Control3D;
};

template <> struct Type<haylen::graphics3d::CameraShake3D> {
    static constexpr const char* kName = "haylen.CameraShake3D";
    using Storage = haylen::graphics3d::CameraShake3D;
};

template <> struct Type<haylen::graphics3d::CameraTransition3D> {
    static constexpr const char* kName = "haylen.CameraTransition3D";
    using Storage = haylen::graphics3d::CameraTransition3D;
};

} // namespace haylen::lua
