#include "3d/animation/Timeline3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "3d/nodes/Nodes3DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::Timeline3D;
using haylen::animation3d::TimelinePlayer3D;

int Timeline3DBinding::create(lua_State* L) {
    if (lua_type(L, 1) == LUA_TSTRING) {
        const std::string_view path = lua::Stack::read<std::string_view>(L, 1);
        push(L, lua::Runtime::getEngine(L).getAssets().load<std::shared_ptr<Timeline3D>>("timeline3d", path));
        return 1;
    }

    push(L, std::make_shared<Timeline3D>(read(L, 1, "animation3d.newTimeline")));
    return 1;
}

Timeline3D Timeline3DBinding::read(lua_State* L, int index, std::string_view function) {
    const haylen::core::Json description = lua::JsonConverter::read(L, index);
    return Timeline3D::read(haylen::core::JsonReader::fromTable(description, function));
}

int Timeline3DBinding::replace(lua_State* L) {
    const std::shared_ptr<Timeline3D> timeline = lua::Userdata::checkShared<Timeline3D>(L, 1);
    Timeline3D fresh = read(L, 2, "timeline:replace");
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    timeline->replace(std::move(fresh));
    return 0;
}

void Timeline3DBinding::push(lua_State* L, std::shared_ptr<Timeline3D> timeline) {
    lua::Userdata::emplace<Timeline3D>(L, std::move(timeline));
}

int Timeline3DBinding::createPlayer(lua_State* L) {
    std::shared_ptr<Timeline3D> timeline = lua::Userdata::checkShared<Timeline3D>(L, 1);
    const haylen::nodes3d::Node3D root = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2);
    TimelinePlayer3D::Options options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kFields});
        fields.read("loop", options.loop);
        fields.read("speed", options.speed);
        fields.read("paused", options.paused);
        fields.read("time", options.time);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto player = std::make_shared<TimelinePlayer3D>(std::move(timeline), root, engine.getService<haylen::nodes::NodesPlugin>().getComponentTypes(), options);
    engine.getService<haylen::animation3d::Animation3DPlugin>().track(player);
    lua::Userdata::emplace<TimelinePlayer3D>(L, std::move(player));
    return 1;
}

TimelinePlayer3D& Timeline3DBinding::check(lua_State* L) {
    return lua::Userdata::check<TimelinePlayer3D>(L, 1);
}

int Timeline3DBinding::name(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Timeline3D>(L, 1).getName());
    return 1;
}

int Timeline3DBinding::duration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Timeline3D>(L, 1).getDuration());
    return 1;
}

void Timeline3DBinding::pushList(lua_State* L, std::size_t count) {
    lua_createtable(L, static_cast<int>(count), 0);
    lua::JsonConverter::markArray(L, lua_gettop(L));
}

template <typename T> void Timeline3DBinding::setField(lua_State* L, const char* name, const T& value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

int Timeline3DBinding::clips(lua_State* L) {
    const std::span<const Timeline3D::ClipTrack> tracks = lua::Userdata::check<Timeline3D>(L, 1).getClips();
    pushList(L, tracks.size());
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        lua_createtable(L, 0, 2);
        setField(L, "node", tracks[index].node);
        pushSegments(L, tracks[index].segments);
        lua_setfield(L, -2, "segments");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Timeline3DBinding::pushSegments(lua_State* L, std::span<const Timeline3D::ClipSegment> segments) {
    pushList(L, segments.size());
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const Timeline3D::ClipSegment& segment = segments[index];
        lua_createtable(L, 0, 6);
        setField(L, "start", segment.start);
        setField(L, "duration", segment.duration);
        setField(L, "clip", segment.clip);
        setField(L, "offset", segment.offset);
        setField(L, "speed", segment.speed);
        setField(L, "ease", segment.ease);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int Timeline3DBinding::cameras(lua_State* L) {
    const std::span<const Timeline3D::CameraCut> cuts = lua::Userdata::check<Timeline3D>(L, 1).getCameras();
    pushList(L, cuts.size());
    for (std::size_t index = 0; index < cuts.size(); ++index) {
        lua_createtable(L, 0, 2);
        setField(L, "time", cuts[index].time);
        setField(L, "node", cuts[index].node);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Timeline3DBinding::sounds(lua_State* L) {
    const std::span<const Timeline3D::SoundSegment> segments = lua::Userdata::check<Timeline3D>(L, 1).getSounds();
    pushList(L, segments.size());
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const Timeline3D::SoundSegment& segment = segments[index];
        lua_createtable(L, 0, 5);
        setField(L, "start", segment.start);
        setField(L, "duration", segment.duration);
        setField(L, "node", segment.node);
        setField(L, "offset", segment.offset);
        if (!segment.sound.empty()) {
            setField(L, "sound", segment.sound);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Timeline3DBinding::events(lua_State* L) {
    const std::span<const haylen::animation::Event> list = lua::Userdata::check<Timeline3D>(L, 1).getEvents();
    pushList(L, list.size());
    for (std::size_t index = 0; index < list.size(); ++index) {
        lua_createtable(L, 0, 3);
        setField(L, "time", list[index].time);
        setField(L, "name", list[index].name);
        if (!list[index].data.is_null()) {
            setField(L, "data", list[index].data);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Timeline3DBinding::properties(lua_State* L) {
    const std::span<const Timeline3D::PropertyTrack> tracks = lua::Userdata::check<Timeline3D>(L, 1).getProperties();
    pushList(L, tracks.size());
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Timeline3D::PropertyTrack& track = tracks[index];
        lua_createtable(L, 0, 3);
        setField(L, "node", track.node);
        if (track.target == Timeline3D::Target::Component) {
            setField(L, "property", track.component + "." + track.property);
        } else {
            setField(L, "property", track.target);
        }

        pushKeys(L, track.keys);
        lua_setfield(L, -2, "keys");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Timeline3DBinding::pushKeys(lua_State* L, std::span<const Timeline3D::Key> keys) {
    pushList(L, keys.size());
    for (std::size_t index = 0; index < keys.size(); ++index) {
        lua_createtable(L, 0, 4);
        setField(L, "time", keys[index].time);
        setField(L, "value", keys[index].value);
        setField(L, "interpolation", keys[index].interpolation);
        setField(L, "ease", keys[index].ease);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int Timeline3DBinding::getTimeline(lua_State* L) {
    push(L, std::const_pointer_cast<Timeline3D>(check(L).getTimeline()));
    return 1;
}

int Timeline3DBinding::getRoot(lua_State* L) {
    lua::Userdata::emplace<haylen::nodes3d::Node3D>(L, check(L).getRoot());
    return 1;
}

int Timeline3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int Timeline3DBinding::setTime(lua_State* L) {
    TimelinePlayer3D& player = check(L);
    const float time = lua::Stack::read<float>(L, 3);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.setTime(time);
    return 0;
}

int Timeline3DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int Timeline3DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int Timeline3DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int Timeline3DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int Timeline3DBinding::paused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int Timeline3DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

// The camera node of the cut at the time, or nil for a sequence without cuts.
int Timeline3DBinding::camera(lua_State* L) {
    pushCamera(L, check(L).getCamera());
    return 1;
}

void Timeline3DBinding::pushCamera(lua_State* L, const haylen::nodes3d::Node3D& camera) {
    if (camera.isValid()) {
        lua::Userdata::emplace<haylen::nodes3d::Node3D>(L, camera);
    } else {
        lua_pushnil(L);
    }
}

int Timeline3DBinding::play(lua_State* L) {
    TimelinePlayer3D& player = check(L);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.play();
    return 0;
}

int Timeline3DBinding::pause(lua_State* L) {
    check(L).pause();
    return 0;
}

int Timeline3DBinding::stop(lua_State* L) {
    TimelinePlayer3D& player = check(L);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.stop();
    return 0;
}

int Timeline3DBinding::update(lua_State* L) {
    TimelinePlayer3D& player = check(L);
    const float delta = lua::Stack::read<float>(L, 2);
    const lua::animation::AnimationEvents::UpdateScope scope(L);
    player.update(delta);
    return 0;
}

// Listens with `on('event', 'complete' or 'cameraCut', listener, {owner})`, called with the table of every event the player passes, of the end of a sequence that plays once and of every change of the camera. A listener ends with its owner, and without one it takes the default owner, or else the object itself.
int Timeline3DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    TimelinePlayer3D& player = check(L);
    static constexpr std::array<Kind, 3> kKinds{Kind::Event, Kind::Complete, Kind::CameraCut};
    const Kind kind = lua::animation::AnimationEvents::readKind(L, "timeline player", kKinds);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    if (kind == Kind::CameraCut) {
        lua::Owners::pushConnection(L, listener, listenForCuts(L, player, listener));
        return 1;
    }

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

haylen::core::Connection Timeline3DBinding::listenForCuts(lua_State* L, TimelinePlayer3D& player, const lua::Owners::Listener& listener) {
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return player.cameraCut.connect([function = listener.function, main, played = &player](const TimelinePlayer3D::CameraCut& cut) {
        const auto addCamera = [&cut](lua_State* state) {
            pushCamera(state, cut.camera);
            lua_setfield(state, -2, "camera");
        };
        const haylen::core::FunctionRef<void(lua_State*)> fields(addCamera);
        lua::animation::AnimationEvents::notify(*function, main, {.name = played->getTimeline()->getName(), .time = cut.time, .fields = &fields});
    }, {.owner = listener.lifetime});
    // clang-format on
}

void Timeline3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Timeline3D>(L).property("name", &lua::Binding::native<&name>).property("duration", &lua::Binding::native<&duration>).property("clips", &lua::Binding::native<&clips>).property("cameras", &lua::Binding::native<&cameras>).property("sounds", &lua::Binding::native<&sounds>).property("events", &lua::Binding::native<&events>).property("properties", &lua::Binding::native<&properties>).function("replace", &lua::Binding::native<&replace>).install();
    lua::ClassBuilder<TimelinePlayer3D>(L).property("timeline", &lua::Binding::native<&getTimeline>).property("root", &lua::Binding::native<&getRoot>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("paused", &lua::Binding::native<&paused>).property("finished", &lua::Binding::native<&finished>).property("camera", &lua::Binding::native<&camera>).function("play", &lua::Binding::native<&play>).function("pause", &lua::Binding::native<&pause>).function("stop", &lua::Binding::native<&stop>).function("update", &lua::Binding::native<&update>).function("on", &lua::Binding::native<&on>).install();
    lua::RegisteredObjects::add<Timeline3D>(L);
    lua::RegisteredObjects::add<TimelinePlayer3D>(L);
}

} // namespace haylen::lua::animation3d
