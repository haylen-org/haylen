#include "3d/graphics/CameraEffects3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

int CameraEffects3DBinding::createLens(lua_State* L) {
    haylen::graphics3d::Lens3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kLensFields});
        lua::Table::readField(L, 1, "chromaticAberration", options.chromaticAberration);
        lua::Table::readField(L, 1, "distortion", options.distortion);
        lua::Table::readField(L, 1, "sharpen", options.sharpen);
        lua::Table::readField(L, 1, "vignette", options.vignette);
        lua::Table::readField(L, 1, "vignetteSmoothness", options.vignetteSmoothness);
        lua::Table::readField(L, 1, "vignetteRoundness", options.vignetteRoundness);
        lua::Table::readField(L, 1, "grain", options.grain);
        lua::Table::readField(L, 1, "grainSize", options.grainSize);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::Lens3D>(L, std::make_shared<haylen::graphics3d::Lens3D>(engine.getGraphics(), options));
    return 1;
}

int CameraEffects3DBinding::createDepthOfField(lua_State* L) {
    haylen::graphics3d::DepthOfField3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kDepthOfFieldFields});
        lua::Table::readField(L, 1, "mode", options.mode);
        lua::Table::readField(L, 1, "focusDistance", options.focusDistance);
        lua::Table::readField(L, 1, "focusRange", options.focusRange);
        lua::Table::readField(L, 1, "nearTransition", options.nearTransition);
        lua::Table::readField(L, 1, "farTransition", options.farTransition);
        lua::Table::readField(L, 1, "maxBlur", options.maxBlur);
        lua::Table::readField(L, 1, "blades", options.blades);
        lua::Table::readField(L, 1, "bandCenter", options.bandCenter);
        lua::Table::readField(L, 1, "bandWidth", options.bandWidth);
        lua::Table::readField(L, 1, "bandTransition", options.bandTransition);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::DepthOfField3D>(L, std::make_shared<haylen::graphics3d::DepthOfField3D>(engine.getGraphics(), options));
    return 1;
}

int CameraEffects3DBinding::createMotionBlur(lua_State* L) {
    haylen::graphics3d::MotionBlur3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kMotionBlurFields});
        lua::Table::readField(L, 1, "intensity", options.intensity);
        lua::Table::readField(L, 1, "maxLength", options.maxLength);
        lua::Table::readField(L, 1, "samples", options.samples);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::MotionBlur3D>(L, std::make_shared<haylen::graphics3d::MotionBlur3D>(engine.getGraphics(), options));
    return 1;
}

int CameraEffects3DBinding::createRadialBlur(lua_State* L) {
    haylen::graphics3d::RadialBlur3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kRadialBlurFields});
        lua::Table::readField(L, 1, "mode", options.mode);
        lua::Table::readField(L, 1, "strength", options.strength);
        lua::Table::readField(L, 1, "center", options.center);
        lua::Table::readField(L, 1, "samples", options.samples);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<haylen::graphics3d::RadialBlur3D>(L, std::make_shared<haylen::graphics3d::RadialBlur3D>(engine.getGraphics(), options));
    return 1;
}

void CameraEffects3DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics3d::Lens3D>(L).property("chromaticAberration", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::chromaticAberration>>).property("distortion", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::distortion>>).property("sharpen", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::sharpen>>).property("vignette", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignette>>).property("vignetteSmoothness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteSmoothness>>).property("vignetteRoundness", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::vignetteRoundness>>).property("grain", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grain>>).property("grainSize", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::Lens3D, &haylen::graphics3d::Lens3D::Options::grainSize>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::Lens3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::Lens3D>).install();
    lua::ClassBuilder<haylen::graphics3d::DepthOfField3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::mode>>).property("focusDistance", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusDistance>>).property("focusRange", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::focusRange>>).property("nearTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::nearTransition>>).property("farTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::farTransition>>).property("maxBlur", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::maxBlur>>).property("blades", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::blades>>).property("bandCenter", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandCenter>>).property("bandWidth", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandWidth>>).property("bandTransition", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::DepthOfField3D, &haylen::graphics3d::DepthOfField3D::Options::bandTransition>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::DepthOfField3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::DepthOfField3D>).install();
    lua::ClassBuilder<haylen::graphics3d::MotionBlur3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::intensity>>).property("maxLength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::maxLength>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::MotionBlur3D, &haylen::graphics3d::MotionBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::MotionBlur3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::MotionBlur3D>).install();
    lua::ClassBuilder<haylen::graphics3d::RadialBlur3D>(L).property("mode", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::mode>>).property("strength", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::strength>>).property("center", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::center>>).property("samples", &lua::Binding::native<&ViewEffect3DBinding::getOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<haylen::graphics3d::RadialBlur3D, &haylen::graphics3d::RadialBlur3D::Options::samples>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<haylen::graphics3d::RadialBlur3D>>).meta("__eq", &lua::Userdata::equal<haylen::graphics3d::RadialBlur3D>).install();
}

} // namespace haylen::lua::graphics3d
