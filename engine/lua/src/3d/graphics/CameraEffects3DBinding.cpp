#include "3d/graphics/CameraEffects3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

haylen::graphics3d::Lens3D::Options CameraEffects3DBinding::readLensOptions(lua_State* L, int index) {
    haylen::graphics3d::Lens3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kLensFields});
    lua::Table::readField(L, index, "chromaticAberration", options.chromaticAberration);
    lua::Table::readField(L, index, "distortion", options.distortion);
    lua::Table::readField(L, index, "sharpen", options.sharpen);
    lua::Table::readField(L, index, "vignette", options.vignette);
    lua::Table::readField(L, index, "vignetteSmoothness", options.vignetteSmoothness);
    lua::Table::readField(L, index, "vignetteRoundness", options.vignetteRoundness);
    lua::Table::readField(L, index, "grain", options.grain);
    lua::Table::readField(L, index, "grainSize", options.grainSize);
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
    lua::Table::checkFields(L, index, {kDepthOfFieldFields});
    lua::Table::readField(L, index, "mode", options.mode);
    lua::Table::readField(L, index, "focusDistance", options.focusDistance);
    lua::Table::readField(L, index, "focusRange", options.focusRange);
    lua::Table::readField(L, index, "nearTransition", options.nearTransition);
    lua::Table::readField(L, index, "farTransition", options.farTransition);
    lua::Table::readField(L, index, "maxBlur", options.maxBlur);
    lua::Table::readField(L, index, "blades", options.blades);
    lua::Table::readField(L, index, "bandCenter", options.bandCenter);
    lua::Table::readField(L, index, "bandWidth", options.bandWidth);
    lua::Table::readField(L, index, "bandTransition", options.bandTransition);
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
    lua::Table::checkFields(L, index, {kMotionBlurFields});
    lua::Table::readField(L, index, "intensity", options.intensity);
    lua::Table::readField(L, index, "maxLength", options.maxLength);
    lua::Table::readField(L, index, "samples", options.samples);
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
    lua::Table::checkFields(L, index, {kRadialBlurFields});
    lua::Table::readField(L, index, "mode", options.mode);
    lua::Table::readField(L, index, "strength", options.strength);
    lua::Table::readField(L, index, "center", options.center);
    lua::Table::readField(L, index, "samples", options.samples);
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

void CameraEffects3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<haylen::graphics3d::Lens3D, haylen::graphics3d::Lens3D::Options, &readLensOptions, &pushLensOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::DepthOfField3D, haylen::graphics3d::DepthOfField3D::Options, &readDepthOfFieldOptions, &pushDepthOfFieldOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::MotionBlur3D, haylen::graphics3d::MotionBlur3D::Options, &readMotionBlurOptions, &pushMotionBlurOptions>(L);
    lua::PostEffects3D::add<haylen::graphics3d::RadialBlur3D, haylen::graphics3d::RadialBlur3D::Options, &readRadialBlurOptions, &pushRadialBlurOptions>(L);
    lua::ClassBuilder<haylen::graphics3d::Lens3D>(L).property("chromaticAberration", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>).property("distortion", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>).property("sharpen", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>).property("vignette", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>).property("vignetteSmoothness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>).property("vignetteRoundness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>).property("grain", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>).property("grainSize", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::Lens3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::Lens3D>).install();
    lua::ClassBuilder<haylen::graphics3d::DepthOfField3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>).property("focusDistance", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>).property("focusRange", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>).property("nearTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>).property("farTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>).property("maxBlur", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>).property("blades", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>).property("bandCenter", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>).property("bandWidth", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>).property("bandTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::DepthOfField3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::DepthOfField3D>).install();
    lua::ClassBuilder<haylen::graphics3d::MotionBlur3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>).property("maxLength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::MotionBlur3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::MotionBlur3D>).install();
    lua::ClassBuilder<haylen::graphics3d::RadialBlur3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>).property("strength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>).property("center", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::RadialBlur3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::RadialBlur3D>).install();
}

} // namespace haylen::lua::graphics3d
