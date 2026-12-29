#include "2d/physics/SoundOcclusion2DBinding.hpp"

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/PhysicsWorldQuery2DBinding.hpp"
#include "audio/AudioBinding.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

using haylen::physics2d::SoundOcclusion2D;

SoundOcclusion2D& SoundOcclusion2DBinding::check(lua_State* L) {
    return Owned::check(L, "2D sound occlusion");
}

// Makes an occlusion with `world:addSoundOcclusion([{direct, reverb, spread, smoothing, mask, sensors, ignore}])` for the mixer of the app. Its user value is the world object.
int SoundOcclusion2DBinding::addSoundOcclusion(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    const auto mixer = lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
    if (!mixer.isPresent()) {
        throw std::runtime_error("The app has no audio, so no sound occlusion can follow its voices. Keep the plugin \"haylen.audio\" in the \"engine\" section of \"haylen.json\".");
    }

    Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kOcclusionFields, PhysicsWorldQuery2DBinding::kFilterFields});
        fields.read("direct", options.direct);
        fields.read("reverb", options.reverb);
        fields.read("spread", options.spread);
        fields.read("smoothing", options.smoothing);
        PhysicsWorldQuery2DBinding::Filter filter;
        PhysicsWorldQuery2DBinding::readFilterFields(L, 2, fields, filter, false);
        options.mask = filter.mask;
        options.sensors = filter.sensors;
        options.ignore = std::move(filter.ignore);
    }

    lua::Userdata::emplace<Owned::Scripted>(L, world, std::make_shared<SoundOcclusion2D>(*world, mixer, std::move(options)));
    Owned::keep(L);
    return 1;
}

int SoundOcclusion2DBinding::addVoice(lua_State* L) {
    check(L).addVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id);
    return 0;
}

int SoundOcclusion2DBinding::removeVoice(lua_State* L) {
    check(L).removeVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id);
    return 0;
}

int SoundOcclusion2DBinding::hasVoice(lua_State* L) {
    lua::Stack::push(L, check(L).hasVoice(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id));
    return 1;
}

// Returns the smoothed share of the rays of the voice that a body blocks, from 0 to 1, with `blocked(voice)`.
int SoundOcclusion2DBinding::getBlocked(lua_State* L) {
    lua::Stack::push(L, check(L).getBlocked(lua::Userdata::check<lua::audio::AudioBinding::Voice>(L, 2).id));
    return 1;
}

int SoundOcclusion2DBinding::getCount(lua_State* L) {
    lua::Stack::push(L, check(L).size());
    return 1;
}

template <auto Field> int SoundOcclusion2DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field, typename Value> int SoundOcclusion2DBinding::setOption(lua_State* L) {
    SoundOcclusion2D& occlusion = check(L);
    Options options = occlusion.getOptions();
    options.*Field = lua::Stack::read<Value>(L, 3);
    occlusion.setOptions(std::move(options));
    return 0;
}

int SoundOcclusion2DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().mask));
    return 1;
}

int SoundOcclusion2DBinding::setMask(lua_State* L) {
    SoundOcclusion2D& occlusion = check(L);
    Options options = occlusion.getOptions();
    options.mask = CollisionShape2DBinding::readCategories(L, 3, "a 2D physics query", "mask");
    occlusion.setOptions(std::move(options));
    return 0;
}

int SoundOcclusion2DBinding::getIgnore(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D>& ignored = check(L).getOptions().ignore;
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(ignored.size()), 0);
    for (std::size_t index = 0; index < ignored.size(); ++index) {
        Physics2DBinding::push(L, world, ignored[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Takes one body or a list of bodies, as the option `ignore` does, or `nil` for none.
int SoundOcclusion2DBinding::setIgnore(lua_State* L) {
    SoundOcclusion2D& occlusion = check(L);
    lua_settop(L, 3);
    Options options = occlusion.getOptions();
    options.ignore = lua_isnil(L, 3) ? std::vector<haylen::physics2d::Body2D>{} : PhysicsWorldQuery2DBinding::readBodies(L, 3);
    occlusion.setOptions(std::move(options));
    return 0;
}

void SoundOcclusion2DBinding::install(lua_State* L) {
    lua::ClassBuilder<Owned::Scripted>(L).function("addVoice", &lua::Binding::native<&addVoice>).function("removeVoice", &lua::Binding::native<&removeVoice>).function("hasVoice", &lua::Binding::native<&hasVoice>).function("blocked", &lua::Binding::native<&getBlocked>).function("remove", &lua::Binding::native<&Owned::remove>).property("valid", &lua::Binding::native<&Owned::isValid>).property("count", &lua::Binding::native<&getCount>).property("direct", &lua::Binding::native<&getOption<&Options::direct>>, &lua::Binding::native<&setOption<&Options::direct, float>>).property("reverb", &lua::Binding::native<&getOption<&Options::reverb>>, &lua::Binding::native<&setOption<&Options::reverb, float>>).property("spread", &lua::Binding::native<&getOption<&Options::spread>>, &lua::Binding::native<&setOption<&Options::spread, float>>).property("smoothing", &lua::Binding::native<&getOption<&Options::smoothing>>, &lua::Binding::native<&setOption<&Options::smoothing, float>>).property("sensors", &lua::Binding::native<&getOption<&Options::sensors>>, &lua::Binding::native<&setOption<&Options::sensors, bool>>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("ignore", &lua::Binding::native<&getIgnore>, &lua::Binding::native<&setIgnore>).install();
}

} // namespace haylen::lua::physics2d
