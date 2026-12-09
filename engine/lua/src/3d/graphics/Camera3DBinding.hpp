#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Rect.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Camera3D> {
    static constexpr const char* name = "haylen.Camera3D";
    using Storage = haylen::graphics3d::Camera3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Camera3D` class of `haylen.graphics3d`. Its methods place points in a destination that is the visible design area of the screen unless they name one, such as the pixels of a render target.
class Camera3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a camera with `newCamera([options])`, whose options are the properties of a camera.
    static int create(lua_State* L);

    // Reads the destination at the index, or the visible design area of the screen when the call names none, for every binding that places points through a camera.
    [[nodiscard]] static haylen::math::Rect readDestination(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 38> kFields{"position", "rotation", "projection", "fieldOfView", "fovAxis", "orthographicSize", "edges", "nearPlane", "farPlane", "logarithmicDepth", "physical", "exposure", "autoExposure", "toneMapping", "toneSettings", "agxLook", "whitePoint", "grading", "obliquePlane", "viewport", "scissor", "layers", "clear", "clearColor", "background", "depthPrepass", "transparency", "jitter", "antialiasing", "samples", "resolutionScale", "colorFormat", "outputColorSpace", "screen", "stereo", "effects", "postEffects", "target"};
    static constexpr std::array<std::string_view, 4> kEdgeFields{"left", "right", "bottom", "top"};
    static constexpr std::array<std::string_view, 5> kPhysicalFields{"focalLength", "sensor", "aperture", "shutterTime", "iso"};
    static constexpr std::array<std::string_view, 3> kScreenFields{"lowerLeft", "lowerRight", "upperLeft"};
    static constexpr std::array<std::string_view, 3> kBackgroundFields{"image", "fit", "intensity"};
    static constexpr std::array<std::string_view, 4> kStereoFields{"eyeSeparation", "convergence", "layout", "swapEyes"};
    static constexpr std::array<std::string_view, 5> kAutoExposureFields{"minStops", "maxStops", "compensation", "speedUp", "speedDown"};
    static constexpr std::array<std::string_view, 11> kGradingFields{"temperature", "tint", "hue", "saturation", "contrast", "brightness", "lift", "gamma", "gain", "lut", "lutStrength"};

    static int getEdges(lua_State* L);
    static int setEdges(lua_State* L);
    static int getPhysical(lua_State* L);
    static int setPhysical(lua_State* L);
    static int getScreen(lua_State* L);
    static int setScreen(lua_State* L);
    static int getBackground(lua_State* L);
    static int setBackground(lua_State* L);
    static int getStereo(lua_State* L);
    static int setStereo(lua_State* L);
    static int getAutoExposure(lua_State* L);
    static int setAutoExposure(lua_State* L);
    static int getGrading(lua_State* L);
    static int setGrading(lua_State* L);
    static int eyeProjectionMatrix(lua_State* L);
    static int getScissor(lua_State* L);
    static int setScissor(lua_State* L);
    static int getAntialiasing(lua_State* L);
    static int setAntialiasing(lua_State* L);
    static int getSamples(lua_State* L);
    static int setSamples(lua_State* L);
    static int getColorFormat(lua_State* L);
    static int setColorFormat(lua_State* L);
    static int lookAt(lua_State* L);
    static int projectionMatrix(lua_State* L);
    static int viewArea(lua_State* L);
    static int project(lua_State* L);
    static int unproject(lua_State* L);
    static int ray(lua_State* L);
};

} // namespace haylen::lua::graphics3d
