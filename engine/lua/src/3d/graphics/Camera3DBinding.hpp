#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Rect2D.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Camera3D> {
    static constexpr const char* kName = "haylen.Camera3D";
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
    [[nodiscard]] static haylen::math::Rect2D readDestination(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 49> kFields{"position", "rotation", "projection", "fieldOfView", "fovAxis", "orthographicSize", "edges", "nearPlane", "farPlane", "logarithmicDepth", "physical", "exposure", "autoExposure", "post", "obliquePlane", "viewport", "scissor", "layers", "clear", "clearColor", "background", "clipPlanes", "clipMode", "environment", "fog", "occlusionCulling", "lodFadeDuration", "depthPrepass", "transparency", "debugView", "jitter", "antialiasing", "samples", "resolutionScale", "renderHeight", "dynamicResolution", "upscaling", "sharpness", "variableRateShading", "shadingRateContrast", "pathTracing", "colorFormat", "outputColorSpace", "screen", "stereo", "stereoEye", "effects", "parameters", "target"};
    static constexpr std::array<std::string_view, 4> kEdgeFields{"left", "right", "bottom", "top"};
    static constexpr std::array<std::string_view, 5> kPhysicalFields{"focalLength", "sensor", "aperture", "shutterTime", "iso"};
    static constexpr std::array<std::string_view, 3> kScreenFields{"lowerLeft", "lowerRight", "upperLeft"};
    static constexpr std::array<std::string_view, 9> kBackgroundFields{"image", "fit", "intensity", "projection", "layout", "rotation", "transform", "depth", "depthTransform"};
    static constexpr std::array<std::string_view, 5> kStereoFields{"eyeSeparation", "convergence", "layout", "swapEyes", "lenses"};
    static constexpr std::array<std::string_view, 7> kLensFields{"displayWidth", "separation", "height", "displayDistance", "fieldOfView", "distortion", "aberration"};
    static constexpr std::array<std::string_view, 5> kAutoExposureFields{"minStops", "maxStops", "compensation", "speedUp", "speedDown"};
    static constexpr std::array<std::string_view, 4> kPathTracingFields{"samples", "bounces", "denoise", "frameTime"};
    static constexpr std::array<std::string_view, 6> kPostFields{"effects", "toneMapping", "toneSettings", "agxLook", "whitePoint", "grading"};
    static constexpr std::array<std::string_view, 3> kMaskFields{"layers", "stencil", "invert"};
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
    static void pushLenses(lua_State* L, const haylen::graphics3d::Camera3D::Lenses& lenses);
    [[nodiscard]] static haylen::graphics3d::Camera3D::Lenses readLenses(lua_State* L, int index);
    static int getAutoExposure(lua_State* L);
    static int setAutoExposure(lua_State* L);
    static int getPathTracing(lua_State* L);
    static int setPathTracing(lua_State* L);
    static int pathTracingProgress(lua_State* L);
    static void pushGrading(lua_State* L, const haylen::graphics3d::Camera3D::Grading& grading);
    [[nodiscard]] static haylen::graphics3d::Camera3D::Grading readGrading(lua_State* L, int index);
    static int getPost(lua_State* L);
    static int setPost(lua_State* L);
    static void checkPostKeys(lua_State* L, int index, const std::vector<std::string>& names);
    [[nodiscard]] static haylen::graphics3d::PostSettings3D readPostSettings(lua_State* L, int index, const haylen::graphics3d::Renderer3D& renderer, const std::string& name);
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::PostEffect3D> findPostEffect(const haylen::graphics3d::Renderer3D& renderer, const std::string& name);
    static void readPostEffect(lua_State* L, int index, const haylen::graphics3d::Renderer3D& renderer, haylen::graphics3d::Camera3D::PostEffect& effect);
    [[nodiscard]] static haylen::graphics3d::Camera3D::PostMask readPostMask(lua_State* L, int index, const std::string& name);
    static void pushPostEffect(lua_State* L, const haylen::graphics3d::Camera3D::PostEffect& effect);
    static int eyeProjectionMatrix(lua_State* L);
    // The environment of the camera, which reads `nil` for a camera that takes the environment of its world and takes it away when set to `nil`.
    static int getEnvironment(lua_State* L);
    static int setEnvironment(lua_State* L);
    // The fog of the camera, which reads `nil` for a camera that takes the fog of its world and takes it away when set to `nil`.
    static int getFog(lua_State* L);
    static int setFog(lua_State* L);
    static int getScissor(lua_State* L);
    static int setScissor(lua_State* L);
    static int getAntialiasing(lua_State* L);
    static int setAntialiasing(lua_State* L);
    static int getSamples(lua_State* L);
    static int setSamples(lua_State* L);
    static int getRenderHeight(lua_State* L);
    static int setRenderHeight(lua_State* L);
    static int getDynamicResolution(lua_State* L);
    static int setDynamicResolution(lua_State* L);
    static int getColorFormat(lua_State* L);

    // Returns the exposure value at ISO 100 of the physical camera with `ev100()`, or nil for a camera without one.
    static int ev100(lua_State* L);
    static int setColorFormat(lua_State* L);
    static int lookAt(lua_State* L);
    static int projectionMatrix(lua_State* L);
    static int viewArea(lua_State* L);
    static int project(lua_State* L);
    static int unproject(lua_State* L);
    static int ray(lua_State* L);
    static int frustum(lua_State* L);
};

} // namespace haylen::lua::graphics3d
