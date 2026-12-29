#include "2d/animation/ClipPlayer2DBinding.hpp"

#include <utility>

#include "2d/animation/BoneMask2DBinding.hpp"
#include "2d/animation/Pose2DBinding.hpp"
#include "2d/animation/Skeleton2DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

int ClipPlayer2DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::animation2d::Skeleton2D>& skeleton = lua::Userdata::checkShared<haylen::animation2d::Skeleton2D>(L, 1);
    const std::string_view clip = lua::Stack::read<std::string_view>(L, 2);
    haylen::animation2d::ClipPlayer2D::Options options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPlayerFields});
        fields.read("loop", options.loop);
        fields.read("speed", options.speed);
        fields.read("paused", options.paused);
        fields.read("time", options.time);
    }

    auto player = std::make_shared<haylen::animation2d::ClipPlayer2D>(skeleton, clip, options);
    lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().track(player);
    lua::Userdata::emplace<haylen::animation2d::ClipPlayer2D>(L, std::move(player));
    return 1;
}

haylen::animation2d::ClipPlayer2D& ClipPlayer2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::animation2d::ClipPlayer2D>(L, 1);
}

int ClipPlayer2DBinding::getClip(lua_State* L) {
    lua::Stack::push(L, check(L).getClip().name);
    return 1;
}

int ClipPlayer2DBinding::setClip(lua_State* L) {
    check(L).setClip(lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

int ClipPlayer2DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int ClipPlayer2DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

int ClipPlayer2DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int ClipPlayer2DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int ClipPlayer2DBinding::isPaused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int ClipPlayer2DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int ClipPlayer2DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int ClipPlayer2DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int ClipPlayer2DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

int ClipPlayer2DBinding::elapsed(lua_State* L) {
    lua::Stack::push(L, check(L).getElapsed());
    return 1;
}

int ClipPlayer2DBinding::share(lua_State* L) {
    lua::Stack::push(L, check(L).getShare());
    return 1;
}

int ClipPlayer2DBinding::update(lua_State* L) {
    haylen::animation2d::ClipPlayer2D& player = check(L);
    const float delta = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.update(delta);
    return 0;
}

int ClipPlayer2DBinding::follow(lua_State* L) {
    haylen::animation2d::ClipPlayer2D& player = check(L);
    const float share = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.follow(share);
    return 0;
}

// Samples the clip at the time of the player into a pose with `sample(pose[, weight[, mask]])`, mixed over it by the share, one without it, and the shares of the bone mask, and computes the world transforms of the pose.
int ClipPlayer2DBinding::sample(lua_State* L) {
    return samplePose(L, haylen::animation::LayerMode::Override);
}

// Adds the clip at the time of the player over a pose with `sampleAdditive(pose[, weight[, mask]])`, as its difference from the rest pose by the share, one without it, and the shares of the bone mask, and computes the world transforms of the pose.
int ClipPlayer2DBinding::sampleAdditive(lua_State* L) {
    return samplePose(L, haylen::animation::LayerMode::Additive);
}

int ClipPlayer2DBinding::samplePose(lua_State* L, haylen::animation::LayerMode mode) {
    const haylen::animation2d::ClipPlayer2D& player = check(L);
    haylen::animation2d::Pose2D& pose = lua::Userdata::check<haylen::animation2d::Pose2D>(L, 2);
    const float weight = lua_isnoneornil(L, 3) ? 1.0F : lua::Stack::read<float>(L, 3);
    const haylen::animation2d::BoneMask2D unmasked;
    const haylen::animation2d::BoneMask2D& mask = lua_isnoneornil(L, 4) ? unmasked : lua::Userdata::check<haylen::animation2d::BoneMask2D>(L, 4);
    if (mode == haylen::animation::LayerMode::Additive) {
        player.sampleAdditive(pose, weight, mask);
    } else {
        player.sample(pose, weight, mask);
    }

    pose.computeWorldTransforms();
    return 0;
}

// Listens with `on('event' or 'complete', listener, {owner})`, called with the table of every event the player passes and of the end of a clip that plays once.
int ClipPlayer2DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    haylen::animation2d::ClipPlayer2D& player = check(L);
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

void ClipPlayer2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation2d::ClipPlayer2D>(L).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).property("paused", &lua::Binding::native<&isPaused>, &lua::Binding::native<&setPaused>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("finished", &lua::Binding::native<&finished>).property("elapsed", &lua::Binding::native<&elapsed>).property("share", &lua::Binding::native<&share>).function("update", &lua::Binding::native<&update>).function("follow", &lua::Binding::native<&follow>).function("sample", &lua::Binding::native<&sample>).function("sampleAdditive", &lua::Binding::native<&sampleAdditive>).function("on", &lua::Binding::native<&on>).install();
}

} // namespace haylen::lua::animation2d
