#include "3d/animation/ClipPlayer3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/Track3DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::Clip3D;
using haylen::animation3d::ClipPlayer3D;

ClipPlayer3D& ClipPlayer3DBinding::check(lua_State* L) {
    return lua::Userdata::check<ClipPlayer3D>(L, 1);
}

int ClipPlayer3DBinding::create(lua_State* L) {
    std::shared_ptr<const Clip3D> clip = lua::Userdata::checkShared<Clip3D>(L, 1);
    ClipPlayer3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFields});
        fields.read("loop", options.loop);
        fields.read("speed", options.speed);
        fields.read("paused", options.paused);
        lua_getfield(L, 2, "time");
        if (!lua_isnil(L, -1)) {
            float time = 0.0F;
            lua::Table::readValue(L, "time", time);
            options.time = time;
        }

        lua_pop(L, 1);
    }

    auto player = std::make_shared<ClipPlayer3D>(std::move(clip), options);
    lua::Runtime::getEngine(L).getService<haylen::animation3d::Animation3DPlugin>().track(player);
    lua::Userdata::emplace<ClipPlayer3D>(L, std::move(player));
    return 1;
}

int ClipPlayer3DBinding::getClip(lua_State* L) {
    Clip3DBinding::push(L, check(L).getClipPointer());
    return 1;
}

int ClipPlayer3DBinding::setClip(lua_State* L) {
    check(L).setClip(lua::Userdata::checkShared<Clip3D>(L, 3));
    return 0;
}

int ClipPlayer3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int ClipPlayer3DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

int ClipPlayer3DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int ClipPlayer3DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int ClipPlayer3DBinding::getPaused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int ClipPlayer3DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int ClipPlayer3DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int ClipPlayer3DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int ClipPlayer3DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

int ClipPlayer3DBinding::elapsed(lua_State* L) {
    lua::Stack::push(L, check(L).getElapsed());
    return 1;
}

int ClipPlayer3DBinding::share(lua_State* L) {
    lua::Stack::push(L, check(L).getShare());
    return 1;
}

int ClipPlayer3DBinding::wraps(lua_State* L) {
    lua::Stack::push(L, check(L).getWraps());
    return 1;
}

int ClipPlayer3DBinding::update(lua_State* L) {
    ClipPlayer3D& player = check(L);
    const float delta = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.update(delta);
    return 0;
}

int ClipPlayer3DBinding::follow(lua_State* L) {
    ClipPlayer3D& player = check(L);
    const float share = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.follow(share);
    return 0;
}

// Writes the values of every track with `readValues(buffer[, first])`, laid out as `clip:sample` writes them.
int ClipPlayer3DBinding::readValues(lua_State* L) {
    const std::span<const float> values = check(L).getValues();
    const std::span<float> target = lua::core::FloatBufferBinding::readRange(L, 2);
    if (target.size() < values.size()) {
        throw std::invalid_argument("The buffer holds " + std::to_string(target.size()) + " values from its first one, while the player writes " + std::to_string(values.size()) + ".");
    }

    std::ranges::copy(values, target.begin());
    return 0;
}

// Returns the value of the track of a property of a target with `value(target, property)`, or nil for a track the clip lacks.
int ClipPlayer3DBinding::value(lua_State* L) {
    const ClipPlayer3D& player = check(L);
    pushValue(L, player.getClip(), player.getValues(), lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3));
    return 1;
}

void ClipPlayer3DBinding::pushValue(lua_State* L, const Clip3D& clip, std::span<const float> values, std::string_view target, std::string_view property) {
    const std::optional<std::size_t> found = clip.findTrack(target, property);
    if (!found) {
        lua_pushnil(L);
        return;
    }

    const haylen::animation3d::Track3D& track = clip.getTracks()[*found];
    Track3DBinding::pushValue(L, track, values.subspan(clip.getValueOffset(*found), track.getComponentCount()));
}

// Listens with `on('event' or 'complete', listener, {owner})`, called with the table of every event the player passes and of the end of a clip that plays once. A listener ends with its owner, and without one it takes the default owner, or else the object itself.
int ClipPlayer3DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    ClipPlayer3D& player = check(L);
    static constexpr std::array<Kind, 2> kKinds{Kind::Event, Kind::Complete};
    const Kind kind = lua::animation::AnimationEvents::readKind(L, "clip player", kKinds);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Signal<const haylen::animation::Event&>& signal = kind == Kind::Event ? player.eventFired : player.completed;

    // clang-format off
    haylen::core::Connection connection = signal.connect([function = listener.function, main](const haylen::animation::Event& fired) {
        lua::animation::AnimationEvents::notify(*function, main, {.name = fired.name, .time = fired.time, .data = &fired.data});
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

void ClipPlayer3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ClipPlayer3D>(L).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).property("paused", &lua::Binding::native<&getPaused>, &lua::Binding::native<&setPaused>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("finished", &lua::Binding::native<&finished>).property("elapsed", &lua::Binding::native<&elapsed>).property("share", &lua::Binding::native<&share>).property("wraps", &lua::Binding::native<&wraps>).function("update", &lua::Binding::native<&update>).function("follow", &lua::Binding::native<&follow>).function("readValues", &lua::Binding::native<&readValues>).function("value", &lua::Binding::native<&value>).function("on", &lua::Binding::native<&on>).install();
}

} // namespace haylen::lua::animation3d
