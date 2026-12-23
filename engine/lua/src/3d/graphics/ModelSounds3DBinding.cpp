#include "3d/graphics/ModelSounds3DBinding.hpp"

#include <lua.hpp>

#include <string_view>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ModelSounds3D;

void ModelSounds3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ModelSounds3D> builder(L);
    builder.property("sources", &lua::Binding::native<&getSources>);
    builder.property("volume", &lua::Binding::native<&getVolume>, &lua::Binding::native<&setVolume>);
    builder.property("bus", &lua::Binding::native<&getBus>, &lua::Binding::native<&setBus>);
    builder.function("play", &lua::Binding::native<&play>);
    builder.function("pause", &lua::Binding::native<&pause>);
    builder.function("stop", &lua::Binding::native<&stop>);
    builder.function("state", &lua::Binding::native<&getState>);
    builder.function("gain", &lua::Binding::native<&getGain>);
    builder.function("setGain", &lua::Binding::native<&setGain>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ModelSounds3D>>);
    builder.install();
}

void ModelSounds3DBinding::push(lua_State* L, std::shared_ptr<ModelSounds3D> sounds) {
    lua::Userdata::emplace<ModelSounds3D>(L, std::move(sounds));
}

int ModelSounds3DBinding::getSources(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelSounds3D>(L, 1).getSources());
    return 1;
}

int ModelSounds3DBinding::play(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).play(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int ModelSounds3DBinding::pause(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).pause(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int ModelSounds3DBinding::stop(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).stop(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int ModelSounds3DBinding::getState(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelSounds3D>(L, 1).getState(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int ModelSounds3DBinding::getGain(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelSounds3D>(L, 1).getGain(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int ModelSounds3DBinding::setGain(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).setGain(lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int ModelSounds3DBinding::getVolume(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelSounds3D>(L, 1).getVolume());
    return 1;
}

int ModelSounds3DBinding::setVolume(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).setVolume(lua::Stack::read<float>(L, 3));
    return 0;
}

int ModelSounds3DBinding::getBus(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelSounds3D>(L, 1).getBus());
    return 1;
}

int ModelSounds3DBinding::setBus(lua_State* L) {
    lua::Userdata::check<ModelSounds3D>(L, 1).setBus(lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

} // namespace haylen::lua::graphics3d
