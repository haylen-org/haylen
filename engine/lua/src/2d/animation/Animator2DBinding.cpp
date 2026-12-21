#include "2d/animation/Animator2DBinding.hpp"

#include <utility>

#include "2d/animation/Pose2DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "animation/StateGraphBinding.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation2d {

int Animator2DBinding::create(lua_State* L) {
    auto animator = std::make_shared<haylen::animation2d::Animator2D>(lua::Userdata::checkShared<haylen::animation2d::Pose2D>(L, 1));
    lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().track(animator);
    lua::Userdata::emplace<haylen::animation2d::Animator2D>(L, std::move(animator));
    return 1;
}

haylen::animation2d::Animator2D& Animator2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::animation2d::Animator2D>(L, 1);
}

std::size_t Animator2DBinding::readLayer(lua_State* L, int index) {
    const lua_Integer layer = luaL_optinteger(L, index, 1);
    luaL_argcheck(L, layer >= 1, index, "layers are numbered from one");
    return static_cast<std::size_t>(layer - 1);
}

int Animator2DBinding::pose(lua_State* L) {
    lua::Userdata::emplace<haylen::animation2d::Pose2D>(L, check(L).getPosePointer());
    return 1;
}

int Animator2DBinding::playing(lua_State* L) {
    lua::Stack::push(L, check(L).isPlaying());
    return 1;
}

// Plays a clip with `play(clip, {layer = 1, loop = 'loop', fade = 0})`, crossfading from the clip of the layer over the fade in seconds.
int Animator2DBinding::play(lua_State* L) {
    haylen::animation2d::Animator2D& animator = check(L);
    const std::string_view clip = lua::Stack::read<std::string_view>(L, 2);
    haylen::animation2d::Animator2D::PlayOptions options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPlayFields});
        lua_Integer layer = 1;
        fields.read("layer", layer);
        luaL_argcheck(L, layer >= 1, 3, "layers are numbered from one");
        options.layer = static_cast<std::size_t>(layer - 1);
        fields.read("loop", options.loop);
        fields.read("fade", options.fade);
    }

    animator.play(clip, options);
    return 0;
}

int Animator2DBinding::stop(lua_State* L) {
    check(L).stop(readLayer(L, 2));
    return 0;
}

int Animator2DBinding::setLayerWeight(lua_State* L) {
    check(L).setLayerWeight(readLayer(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator2DBinding::layerWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getLayerWeight(readLayer(L, 2)));
    return 1;
}

int Animator2DBinding::layerClip(lua_State* L) {
    const std::string_view clip = check(L).getLayerClip(readLayer(L, 2));
    if (clip.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, clip);
    return 1;
}

int Animator2DBinding::layerTime(lua_State* L) {
    lua::Stack::push(L, check(L).getLayerTime(readLayer(L, 2)));
    return 1;
}

int Animator2DBinding::setLayerTime(lua_State* L) {
    check(L).setLayerTime(readLayer(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator2DBinding::update(lua_State* L) {
    haylen::animation2d::Animator2D& animator = check(L);
    const float delta = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    animator.update(delta);
    return 0;
}

int Animator2DBinding::sample(lua_State* L) {
    check(L).sample();
    return 0;
}

// Listens with `on('event' or 'complete', listener, {owner})`, called with the table of every event the layers pass and of every clip that played once to its end.
int Animator2DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    haylen::animation2d::Animator2D& animator = check(L);
    static constexpr std::array<Kind, 2> kKinds{Kind::Event, Kind::Complete};
    const Kind kind = lua::animation::AnimationEvents::readKind(L, "animator", kKinds);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Signal<const haylen::animation::Event&>& signal = kind == Kind::Event ? animator.eventFired : animator.completed;

    // clang-format off
    haylen::core::Connection connection = signal.connect([function = listener.function, main](const haylen::animation::Event& fired) {
        lua::animation::AnimationEvents::notify(*function, main, {.name = fired.name, .time = fired.time, .data = &fired.data});
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

std::shared_ptr<haylen::animation::StateGraphPlayer::Target> Animator2DBinding::makeTarget(lua_State* L, int object, int options) {
    lua_Integer layer = 1;
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        const lua::Options fields(L, options, {kTargetFields});
        fields.read("layer", layer);
        luaL_argcheck(L, layer >= 1, options, "layers are numbered from one");
    }

    return std::make_shared<haylen::animation2d::Animator2D::StateGraphTarget>(lua::Userdata::checkShared<haylen::animation2d::Animator2D>(L, object), static_cast<std::size_t>(layer - 1));
}

void Animator2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation2d::Animator2D>(L).property("pose", &lua::Binding::native<&pose>).property("playing", &lua::Binding::native<&playing>).function("play", &lua::Binding::native<&play>).function("stop", &lua::Binding::native<&stop>).function("setLayerWeight", &lua::Binding::native<&setLayerWeight>).function("layerWeight", &lua::Binding::native<&layerWeight>).function("layerClip", &lua::Binding::native<&layerClip>).function("layerTime", &lua::Binding::native<&layerTime>).function("setLayerTime", &lua::Binding::native<&setLayerTime>).function("update", &lua::Binding::native<&update>).function("sample", &lua::Binding::native<&sample>).function("on", &lua::Binding::native<&on>).install();
    lua::animation::StateGraphBinding::addTarget(L, lua::Type<haylen::animation2d::Animator2D>::kName, &makeTarget);
    lua::SnapshotSubjects::add<haylen::animation2d::Animator2D>(L);
}

} // namespace haylen::lua::animation2d
