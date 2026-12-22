#include "3d/animation/AnimatorGroup3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

#include "3d/animation/Animator3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::Animator3D;
using haylen::animation3d::AnimatorGroup3D;

void AnimatorGroup3DBinding::install(lua_State* L) {
    lua::ClassBuilder<AnimatorGroup3D>(L).function("add", &lua::Binding::native<&add>).function("remove", &lua::Binding::native<&remove>).property("animators", &lua::Binding::native<&animators>).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).property("paused", &lua::Binding::native<&getPaused>, &lua::Binding::native<&setPaused>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).function("fadeSpeed", &lua::Binding::native<&fadeSpeed>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("holding", &lua::Binding::native<&getHolding>, &lua::Binding::native<&setHolding>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).install();
}

int AnimatorGroup3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<AnimatorGroup3D>(L, std::make_shared<AnimatorGroup3D>());
    return 1;
}

AnimatorGroup3D& AnimatorGroup3DBinding::check(lua_State* L) {
    return lua::Userdata::check<AnimatorGroup3D>(L, 1);
}

int AnimatorGroup3DBinding::add(lua_State* L) {
    check(L).add(lua::Userdata::check<Animator3D>(L, 2));
    return 0;
}

int AnimatorGroup3DBinding::remove(lua_State* L) {
    check(L).remove(lua::Userdata::check<Animator3D>(L, 2));
    return 0;
}

int AnimatorGroup3DBinding::animators(lua_State* L) {
    const std::span<const Animator3D> members = check(L).getAnimators();
    lua_createtable(L, static_cast<int>(members.size()), 0);
    for (std::size_t index = 0; index < members.size(); ++index) {
        lua::Userdata::emplace<Animator3D>(L, members[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

int AnimatorGroup3DBinding::getClip(lua_State* L) {
    lua::Stack::push(L, check(L).getClip());
    return 1;
}

int AnimatorGroup3DBinding::setClip(lua_State* L) {
    check(L).setClip(lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

int AnimatorGroup3DBinding::getPaused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int AnimatorGroup3DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int AnimatorGroup3DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int AnimatorGroup3DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int AnimatorGroup3DBinding::fadeSpeed(lua_State* L) {
    AnimatorGroup3D& group = check(L);
    const auto speed = lua::Stack::read<float>(L, 2);
    const float seconds = lua_isnoneornil(L, 3) ? 0.0F : lua::Stack::read<float>(L, 3);
    group.fadeSpeed(speed, seconds);
    return 0;
}

int AnimatorGroup3DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int AnimatorGroup3DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int AnimatorGroup3DBinding::getHolding(lua_State* L) {
    lua::Stack::push(L, check(L).isHolding());
    return 1;
}

int AnimatorGroup3DBinding::setHolding(lua_State* L) {
    check(L).setHolding(lua::Stack::read<bool>(L, 3));
    return 0;
}

int AnimatorGroup3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int AnimatorGroup3DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

} // namespace haylen::lua::animation3d
