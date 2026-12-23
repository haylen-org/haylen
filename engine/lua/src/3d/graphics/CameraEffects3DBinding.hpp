#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ColorVision3D.hpp"
#include "haylen/3d/graphics/DepthOfField3D.hpp"
#include "haylen/3d/graphics/FlashReduction3D.hpp"
#include "haylen/3d/graphics/Lens3D.hpp"
#include "haylen/3d/graphics/MotionBlur3D.hpp"
#include "haylen/3d/graphics/RadialBlur3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Lens3D> {
    static constexpr const char* kName = "haylen.Lens3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Lens3D>;
};

template <> struct Type<haylen::graphics3d::DepthOfField3D> {
    static constexpr const char* kName = "haylen.DepthOfField3D";
    using Storage = std::shared_ptr<haylen::graphics3d::DepthOfField3D>;
};

template <> struct Type<haylen::graphics3d::MotionBlur3D> {
    static constexpr const char* kName = "haylen.MotionBlur3D";
    using Storage = std::shared_ptr<haylen::graphics3d::MotionBlur3D>;
};

template <> struct Type<haylen::graphics3d::RadialBlur3D> {
    static constexpr const char* kName = "haylen.RadialBlur3D";
    using Storage = std::shared_ptr<haylen::graphics3d::RadialBlur3D>;
};

template <> struct Type<haylen::graphics3d::ColorVision3D> {
    static constexpr const char* kName = "haylen.ColorVision3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ColorVision3D>;
};

template <> struct Type<haylen::graphics3d::FlashReduction3D> {
    static constexpr const char* kName = "haylen.FlashReduction3D";
    using Storage = std::shared_ptr<haylen::graphics3d::FlashReduction3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Lens3D`, `DepthOfField3D`, `MotionBlur3D`, `RadialBlur3D`, `ColorVision3D` and `FlashReduction3D` classes of `haylen.graphics3d`, the effects of the camera and of the display with options of their own, which are their properties, that `addPostEffect` offers to cameras under a name.
class CameraEffects3DBinding final {
  public:
    static void install(lua_State* L);

    // Create the effects with `newLens([options])`, `newDepthOfField([options])`, `newMotionBlur([options])`, `newRadialBlur([options])`, `newColorVision([options])` and `newFlashReduction([options])`.
    static int createLens(lua_State* L);
    static int createDepthOfField(lua_State* L);
    static int createMotionBlur(lua_State* L);
    static int createRadialBlur(lua_State* L);
    static int createColorVision(lua_State* L);
    static int createFlashReduction(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kLensFields{"chromaticAberration", "distortion", "sharpen", "vignette", "vignetteSmoothness", "vignetteRoundness", "grain", "grainSize"};
    static constexpr std::array<std::string_view, 10> kDepthOfFieldFields{"mode", "focusDistance", "focusRange", "nearTransition", "farTransition", "maxBlur", "blades", "bandCenter", "bandWidth", "bandTransition"};
    static constexpr std::array<std::string_view, 3> kMotionBlurFields{"intensity", "maxLength", "samples"};
    static constexpr std::array<std::string_view, 4> kRadialBlurFields{"mode", "strength", "center", "samples"};
    static constexpr std::array<std::string_view, 2> kColorVisionFields{"vision", "correct"};
    static constexpr std::array<std::string_view, 2> kFlashReductionFields{"maxRise", "always"};

    // Read the options of each effect from the table at the index, or the defaults for `nil`, as its `new` function and the settings of `camera.post` take them, and push them as that table.
    [[nodiscard]] static haylen::graphics3d::Lens3D::Options readLensOptions(lua_State* L, int index);
    static void pushLensOptions(lua_State* L, const haylen::graphics3d::Lens3D::Options& options);
    [[nodiscard]] static haylen::graphics3d::DepthOfField3D::Options readDepthOfFieldOptions(lua_State* L, int index);
    static void pushDepthOfFieldOptions(lua_State* L, const haylen::graphics3d::DepthOfField3D::Options& options);
    [[nodiscard]] static haylen::graphics3d::MotionBlur3D::Options readMotionBlurOptions(lua_State* L, int index);
    static void pushMotionBlurOptions(lua_State* L, const haylen::graphics3d::MotionBlur3D::Options& options);
    [[nodiscard]] static haylen::graphics3d::RadialBlur3D::Options readRadialBlurOptions(lua_State* L, int index);
    static void pushRadialBlurOptions(lua_State* L, const haylen::graphics3d::RadialBlur3D::Options& options);
    [[nodiscard]] static haylen::graphics3d::ColorVision3D::Options readColorVisionOptions(lua_State* L, int index);
    static void pushColorVisionOptions(lua_State* L, const haylen::graphics3d::ColorVision3D::Options& options);
    [[nodiscard]] static haylen::graphics3d::FlashReduction3D::Options readFlashReductionOptions(lua_State* L, int index);
    static void pushFlashReductionOptions(lua_State* L, const haylen::graphics3d::FlashReduction3D::Options& options);
};

} // namespace haylen::lua::graphics3d
