#include "3d/physics/SoundOcclusion3DBinding.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/PhysicsWorldQuery3DBinding.hpp"
#include "audio/AudioBinding.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::SoundOcclusion3D;

SoundOcclusion3D& SoundOcclusion3DBinding::check(lua_State* L) {
    ScriptedOcclusion& scripted = lua::Userdata::check<ScriptedOcclusion>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the sound occlusion was destroyed.");
    }

    return scripted.helper;
}

// Makes an occlusion with `world:addSoundOcclusion([{direct, reverb, spread, smoothing, mask, sensors, ignore}])` for the mixer of the app. Its user value is the world object.
int SoundOcclusion3DBinding::addSoundOcclusion(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    const auto mixer = lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
    if (!mixer.isPresent()) {
        throw std::runtime_error("The app has no audio, so no sound occlusion can follow its voices. Keep the plugin \"haylen.audio\" in the \"engine\" section of \"haylen.json\".");
    }

    Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kOcclusionFields, PhysicsWorldQuery3DBinding::kFilterFields});
        fields.read("direct", options.direct);
        fields.read("reverb", options.reverb);
        fields.read("spread", options.spread);
        fields.read("smoothing", options.smoothing);
        PhysicsWorldQuery3DBinding::Filter filter;
        PhysicsWorldQuery3DBinding::readFilterFields(L, 2, fields, filter);
        options.mask = filter.mask;
        options.sensors = filter.sensors;
        options.ignore = std::move(filter.ignore);
    }

    lua::Userdata::emplace<ScriptedOcclusion>(L, world, mixer, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

int SoundOcclusion3DBinding::addVoice(lua_State* L) {
    check(L).addVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id);
    return 0;
}

int SoundOcclusion3DBinding::removeVoice(lua_State* L) {
    check(L).removeVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id);
    return 0;
}

int SoundOcclusion3DBinding::hasVoice(lua_State* L) {
    lua::Stack::push(L, check(L).hasVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id));
    return 1;
}

// Returns the smoothed share of the rays of the voice that a body blocks, from 0 to 1, with `blocked(voice)`.
int SoundOcclusion3DBinding::getBlocked(lua_State* L) {
    lua::Stack::push(L, check(L).getBlocked(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id));
    return 1;
}

int SoundOcclusion3DBinding::remove(lua_State* L) {
    lua::Userdata::check<ScriptedOcclusion>(L, 1).helper.remove();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

int SoundOcclusion3DBinding::isValid(lua_State* L) {
    const ScriptedOcclusion& scripted = lua::Userdata::check<ScriptedOcclusion>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int SoundOcclusion3DBinding::getCount(lua_State* L) {
    lua::Stack::push(L, check(L).size());
    return 1;
}

template <auto Field> int SoundOcclusion3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field, typename Value> int SoundOcclusion3DBinding::setOption(lua_State* L) {
    SoundOcclusion3D& occlusion = check(L);
    Options options = occlusion.getOptions();
    options.*Field = lua::Stack::read<Value>(L, 3);
    occlusion.setOptions(std::move(options));
    return 0;
}

int SoundOcclusion3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().mask));
    return 1;
}

int SoundOcclusion3DBinding::setMask(lua_State* L) {
    SoundOcclusion3D& occlusion = check(L);
    Options options = occlusion.getOptions();
    options.mask = Body3DBinding::readCategories(L, 3, "a 3D physics query", "mask");
    occlusion.setOptions(std::move(options));
    return 0;
}

int SoundOcclusion3DBinding::getIgnore(lua_State* L) {
    const Options& options = check(L).getOptions();
    lua_getiuservalue(L, 1, 1);
    PhysicsWorldQuery3DBinding::pushIgnored(L, -1, options.ignore);
    return 1;
}

// Takes one body or a list of bodies, as the option `ignore` does.
int SoundOcclusion3DBinding::setIgnore(lua_State* L) {
    SoundOcclusion3D& occlusion = check(L);
    lua_settop(L, 3);
    Options options = occlusion.getOptions();
    options.ignore = PhysicsWorldQuery3DBinding::readIgnored(L);
    occlusion.setOptions(std::move(options));
    return 0;
}

void SoundOcclusion3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedOcclusion>(L).function("addVoice", &lua::Binding::native<&addVoice>).function("removeVoice", &lua::Binding::native<&removeVoice>).function("hasVoice", &lua::Binding::native<&hasVoice>).function("blocked", &lua::Binding::native<&getBlocked>).function("removeVoice", &lua::Binding::native<&removeVoice>).property("valid", &lua::Binding::native<&isValid>).property("count", &lua::Binding::native<&getCount>).property("direct", &lua::Binding::native<&getOption<&Options::direct>>, &lua::Binding::native<&setOption<&Options::direct, float>>).property("reverb", &lua::Binding::native<&getOption<&Options::reverb>>, &lua::Binding::native<&setOption<&Options::reverb, float>>).property("spread", &lua::Binding::native<&getOption<&Options::spread>>, &lua::Binding::native<&setOption<&Options::spread, float>>).property("smoothing", &lua::Binding::native<&getOption<&Options::smoothing>>, &lua::Binding::native<&setOption<&Options::smoothing, float>>).property("sensors", &lua::Binding::native<&getOption<&Options::sensors>>, &lua::Binding::native<&setOption<&Options::sensors, bool>>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("ignore", &lua::Binding::native<&getIgnore>, &lua::Binding::native<&setIgnore>).install();
}

} // namespace haylen::lua::physics3d
