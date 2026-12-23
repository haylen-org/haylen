#include "3d/graphics/CameraEffects3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

haylen::graphics3d::Lens3D::Options CameraEffects3DBinding::readLensOptions(lua_State* L, int index) {
    haylen::graphics3d::Lens3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLensFields});
    fields.read("chromaticAberration", options.chromaticAberration);
    fields.read("distortion", options.distortion);
    fields.read("sharpen", options.sharpen);
    fields.read("vignette", options.vignette);
    fields.read("vignetteSmoothness", options.vignetteSmoothness);
    fields.read("vignetteRoundness", options.vignetteRoundness);
    fields.read("grain", options.grain);
    fields.read("grainSize", options.grainSize);
    return options;
}

void CameraEffects3DBinding::pushLensOptions(lua_State* L, const haylen::graphics3d::Lens3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kLensFields.size()));
    lua::Stack::push(L, options.chromaticAberration);
    lua_setfield(L, -2, "chromaticAberration");
    lua::Stack::push(L, options.distortion);
    lua_setfield(L, -2, "distortion");
    lua::Stack::push(L, options.sharpen);
    lua_setfield(L, -2, "sharpen");
    lua::Stack::push(L, options.vignette);
    lua_setfield(L, -2, "vignette");
    lua::Stack::push(L, options.vignetteSmoothness);
    lua_setfield(L, -2, "vignetteSmoothness");
    lua::Stack::push(L, options.vignetteRoundness);
    lua_setfield(L, -2, "vignetteRoundness");
    lua::Stack::push(L, options.grain);
    lua_setfield(L, -2, "grain");
    lua::Stack::push(L, options.grainSize);
    lua_setfield(L, -2, "grainSize");
}

int CameraEffects3DBinding::createLens(lua_State* L) {
    const haylen::graphics3d::Lens3D::Options options = readLensOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::Lens3D>(L, std::make_shared<haylen::graphics3d::Lens3D>(engine.getGraphics(), options));
    return 1;
}

haylen::graphics3d::DepthOfField3D::Options CameraEffects3DBinding::readDepthOfFieldOptions(lua_State* L, int index) {
    haylen::graphics3d::DepthOfField3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kDepthOfFieldFields});
    fields.read("mode", options.mode);
    fields.read("focusDistance", options.focusDistance);
    fields.read("focusRange", options.focusRange);
    fields.read("nearTransition", options.nearTransition);
    fields.read("farTransition", options.farTransition);
    fields.read("maxBlur", options.maxBlur);
    fields.read("blades", options.blades);
    fields.read("bandCenter", options.bandCenter);
    fields.read("bandWidth", options.bandWidth);
    fields.read("bandTransition", options.bandTransition);
    return options;
}

void CameraEffects3DBinding::pushDepthOfFieldOptions(lua_State* L, const haylen::graphics3d::DepthOfField3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kDepthOfFieldFields.size()));
    lua::Stack::push(L, options.mode);
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, options.focusDistance);
    lua_setfield(L, -2, "focusDistance");
    lua::Stack::push(L, options.focusRange);
    lua_setfield(L, -2, "focusRange");
    lua::Stack::push(L, options.nearTransition);
    lua_setfield(L, -2, "nearTransition");
    lua::Stack::push(L, options.farTransition);
    lua_setfield(L, -2, "farTransition");
    lua::Stack::push(L, options.maxBlur);
    lua_setfield(L, -2, "maxBlur");
    lua::Stack::push(L, options.blades);
    lua_setfield(L, -2, "blades");
    lua::Stack::push(L, options.bandCenter);
    lua_setfield(L, -2, "bandCenter");
    lua::Stack::push(L, options.bandWidth);
    lua_setfield(L, -2, "bandWidth");
    lua::Stack::push(L, options.bandTransition);
    lua_setfield(L, -2, "bandTransition");
}

int CameraEffects3DBinding::createDepthOfField(lua_State* L) {
    const haylen::graphics3d::DepthOfField3D::Options options = readDepthOfFieldOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::DepthOfField3D>(L, std::make_shared<haylen::graphics3d::DepthOfField3D>(engine.getGraphics(), options));
    return 1;
}

haylen::graphics3d::MotionBlur3D::Options CameraEffects3DBinding::readMotionBlurOptions(lua_State* L, int index) {
    haylen::graphics3d::MotionBlur3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kMotionBlurFields});
    fields.read("intensity", options.intensity);
    fields.read("maxLength", options.maxLength);
    fields.read("samples", options.samples);
    return options;
}

void CameraEffects3DBinding::pushMotionBlurOptions(lua_State* L, const haylen::graphics3d::MotionBlur3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kMotionBlurFields.size()));
    lua::Stack::push(L, options.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, options.maxLength);
    lua_setfield(L, -2, "maxLength");
    lua::Stack::push(L, options.samples);
    lua_setfield(L, -2, "samples");
}

int CameraEffects3DBinding::createMotionBlur(lua_State* L) {
    const haylen::graphics3d::MotionBlur3D::Options options = readMotionBlurOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::MotionBlur3D>(L, std::make_shared<haylen::graphics3d::MotionBlur3D>(engine.getGraphics(), options));
    return 1;
}

haylen::graphics3d::RadialBlur3D::Options CameraEffects3DBinding::readRadialBlurOptions(lua_State* L, int index) {
    haylen::graphics3d::RadialBlur3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kRadialBlurFields});
    fields.read("mode", options.mode);
    fields.read("strength", options.strength);
    fields.read("center", options.center);
    fields.read("samples", options.samples);
    return options;
}

void CameraEffects3DBinding::pushRadialBlurOptions(lua_State* L, const haylen::graphics3d::RadialBlur3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kRadialBlurFields.size()));
    lua::Stack::push(L, options.mode);
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, options.strength);
    lua_setfield(L, -2, "strength");
    lua::Stack::push(L, options.center);
    lua_setfield(L, -2, "center");
    lua::Stack::push(L, options.samples);
    lua_setfield(L, -2, "samples");
}

int CameraEffects3DBinding::createRadialBlur(lua_State* L) {
    const haylen::graphics3d::RadialBlur3D::Options options = readRadialBlurOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::RadialBlur3D>(L, std::make_shared<haylen::graphics3d::RadialBlur3D>(engine.getGraphics(), options));
    return 1;
}

haylen::graphics3d::ColorVision3D::Options CameraEffects3DBinding::readColorVisionOptions(lua_State* L, int index) {
    haylen::graphics3d::ColorVision3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kColorVisionFields});
    fields.read("vision", options.vision);
    fields.read("correct", options.correct);
    return options;
}

void CameraEffects3DBinding::pushColorVisionOptions(lua_State* L, const haylen::graphics3d::ColorVision3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kColorVisionFields.size()));
    lua::Stack::push(L, options.vision);
    lua_setfield(L, -2, "vision");
    lua::Stack::push(L, options.correct);
    lua_setfield(L, -2, "correct");
}

int CameraEffects3DBinding::createColorVision(lua_State* L) {
    const haylen::graphics3d::ColorVision3D::Options options = readColorVisionOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::ColorVision3D>(L, std::make_shared<haylen::graphics3d::ColorVision3D>(engine.getGraphics(), options));
    return 1;
}

haylen::graphics3d::FlashReduction3D::Options CameraEffects3DBinding::readFlashReductionOptions(lua_State* L, int index) {
    haylen::graphics3d::FlashReduction3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFlashReductionFields});
    fields.read("maxRise", options.maxRise);
    fields.read("always", options.always);
    return options;
}

void CameraEffects3DBinding::pushFlashReductionOptions(lua_State* L, const haylen::graphics3d::FlashReduction3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kFlashReductionFields.size()));
    lua::Stack::push(L, options.maxRise);
    lua_setfield(L, -2, "maxRise");
    lua::Stack::push(L, options.always);
    lua_setfield(L, -2, "always");
}

int CameraEffects3DBinding::createFlashReduction(lua_State* L) {
    const haylen::graphics3d::FlashReduction3D::Options options = readFlashReductionOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::FlashReduction3D>(L, std::make_shared<haylen::graphics3d::FlashReduction3D>(engine.getGraphics(), options));
    return 1;
}

void CameraEffects3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<haylen::graphics3d::Lens3D, haylen::graphics3d::Lens3D::Options, &readLensOptions, &pushLensOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::DepthOfField3D, haylen::graphics3d::DepthOfField3D::Options, &readDepthOfFieldOptions, &pushDepthOfFieldOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::MotionBlur3D, haylen::graphics3d::MotionBlur3D::Options, &readMotionBlurOptions, &pushMotionBlurOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::RadialBlur3D, haylen::graphics3d::RadialBlur3D::Options, &readRadialBlurOptions, &pushRadialBlurOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::ColorVision3D, haylen::graphics3d::ColorVision3D::Options, &readColorVisionOptions, &pushColorVisionOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::FlashReduction3D, haylen::graphics3d::FlashReduction3D::Options, &readFlashReductionOptions, &pushFlashReductionOptions>(L);
    lua::ClassBuilder<haylen::graphics3d::Lens3D>(L).property("chromaticAberration", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>).property("distortion", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>).property("sharpen", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>).property("vignette", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>).property("vignetteSmoothness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>).property("vignetteRoundness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>).property("grain", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>).property("grainSize", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::Lens3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::Lens3D>>).install();
    lua::ClassBuilder<haylen::graphics3d::DepthOfField3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>).property("focusDistance", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>).property("focusRange", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>).property("nearTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>).property("farTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>).property("maxBlur", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>).property("blades", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>).property("bandCenter", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>).property("bandWidth", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>).property("bandTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::DepthOfField3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::DepthOfField3D>>).install();
    lua::ClassBuilder<haylen::graphics3d::MotionBlur3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>).property("maxLength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::MotionBlur3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::MotionBlur3D>>).install();
    lua::ClassBuilder<haylen::graphics3d::RadialBlur3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>).property("strength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>).property("center", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::RadialBlur3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::RadialBlur3D>>).install();
    lua::ClassBuilder<haylen::graphics3d::ColorVision3D>(L).property("vision", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::ColorVision3D, &haylen::graphics3d::ColorVision3D::Options::vision>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::ColorVision3D, &haylen::graphics3d::ColorVision3D::Options::vision>>).property("correct", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::ColorVision3D, &haylen::graphics3d::ColorVision3D::Options::correct>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::ColorVision3D, &haylen::graphics3d::ColorVision3D::Options::correct>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::ColorVision3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::ColorVision3D>>).install();
    lua::ClassBuilder<haylen::graphics3d::FlashReduction3D>(L).property("maxRise", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::FlashReduction3D, &haylen::graphics3d::FlashReduction3D::Options::maxRise>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::FlashReduction3D, &haylen::graphics3d::FlashReduction3D::Options::maxRise>>).property("always", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::FlashReduction3D, &haylen::graphics3d::FlashReduction3D::Options::always>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::FlashReduction3D, &haylen::graphics3d::FlashReduction3D::Options::always>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::FlashReduction3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics3d::FlashReduction3D>>).install();
}

} // namespace haylen::lua::graphics3d
