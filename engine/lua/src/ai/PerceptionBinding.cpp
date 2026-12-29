#include "ai/PerceptionBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::ai {

haylen::ai::Perception& PerceptionBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::ai::Perception>(L, 1);
}

void PerceptionBinding::push(lua_State* L, std::shared_ptr<haylen::ai::Perception> perception) {
    lua::Userdata::emplace<haylen::ai::Perception>(L, std::move(perception));
    const int perceptionIndex = lua_gettop(L);
    lua::Userdata::emplace<lua::ObjectEvents>(L, "perception", std::type_identity<haylen::ai::PerceptionChange>{});
    lua::Userdata::setField(L, perceptionIndex, "events", -1);
    lua_pop(L, 1);
}

// Creates a perception with `newPerception([{forgetAfter = 5, maxRecords = 32}])`.
int PerceptionBinding::create(lua_State* L) {
    haylen::ai::Perception::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kOptionFields});
        fields.read("forgetAfter", options.forgetAfter);
        fields.read("maxRecords", options.maxRecords);
    }

    push(L, std::make_shared<haylen::ai::Perception>(options));
    return 1;
}

void PerceptionBinding::attach(lua_State* L, int perceptionIndex, int worldIndex, int resolverIndex, bool planar) {
    const int perception = lua_absindex(L, perceptionIndex);
    lua::Userdata::pushField(L, perception, "world");
    const bool other = !lua_isnil(L, -1) && !lua_rawequal(L, -1, worldIndex);
    lua_pop(L, 1);
    if (other) {
        throw std::runtime_error("A perception serves the senses of one physics world.");
    }

    lua::Userdata::setField(L, perception, "world", worldIndex);
    lua::Userdata::setField(L, perception, "resolve", resolverIndex);
    lua_pushboolean(L, planar ? 1 : 0);
    lua::Userdata::setField(L, perception, "planar", -1);
    lua_pop(L, 1);
}

// A target is a body of the world of the perception, which its resolver numbers, or a whole number of the app.
PerceptionBinding::Target PerceptionBinding::readTarget(lua_State* L, int perceptionIndex, int index) {
    const int value = lua_absindex(L, index);
    if (lua_isinteger(L, value)) {
        return {.number = static_cast<std::uint64_t>(lua_tointeger(L, value))};
    }

    lua::Userdata::pushField(L, perceptionIndex, "resolve");
    if (lua_isnil(L, -1) || !lua_isuserdata(L, value)) {
        lua_pop(L, 1);
        throw std::runtime_error("The target of a stimulus is a whole number, or a body of the physics world whose senses publish into the perception.");
    }

    lua_pushvalue(L, value);
    lua_call(L, 1, 1);
    const auto target = static_cast<std::uint64_t>(lua::ValueCheck::readInteger(L, -1));
    lua_pop(L, 1);
    return {.number = target, .body = true};
}

void PerceptionBinding::pushTarget(lua_State* L, int perceptionIndex, const haylen::ai::Perception::Record& record) {
    if (record.target == haylen::ai::Perception::kUnknownTarget) {
        lua_pushnil(L);
        return;
    }

    const auto number = static_cast<lua_Integer>(record.target);
    if (!record.body) {
        lua_pushinteger(L, number);
        return;
    }

    lua::Userdata::pushField(L, perceptionIndex, "resolve");
    lua_pushinteger(L, number);
    lua_call(L, 1, 1);
}

void PerceptionBinding::pushRecord(lua_State* L, int perceptionIndex, const haylen::ai::Perception::Record& record) {
    const int perception = lua_absindex(L, perceptionIndex);
    const haylen::ai::Perception& owner = lua::Userdata::check<haylen::ai::Perception>(L, perception);
    lua_createtable(L, 0, 8);
    pushTarget(L, perception, record);
    lua_setfield(L, -2, "target");
    lua::Stack::push(L, record.sense);
    lua_setfield(L, -2, "sense");
    lua_pushinteger(L, static_cast<lua_Integer>(record.team));
    lua_setfield(L, -2, "team");

    lua::Userdata::pushField(L, perception, "planar");
    const bool planar = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    if (planar) {
        lua::Stack::push(L, haylen::math::Vec2{record.position.x, record.position.y});
    } else {
        lua::Stack::push(L, record.position);
    }
    lua_setfield(L, -2, "position");

    lua::Stack::push(L, record.strength);
    lua_setfield(L, -2, "strength");
    lua::Stack::push(L, record.time);
    lua_setfield(L, -2, "time");
    lua::Stack::push(L, owner.getTime() - record.time);
    lua_setfield(L, -2, "age");
    lua::Stack::push(L, record.sensed);
    lua_setfield(L, -2, "sensed");
}

void PerceptionBinding::dispatch(lua_State* L, int perceptionIndex) {
    const int perception = lua_absindex(L, perceptionIndex);
    const std::shared_ptr<haylen::ai::Perception> owner = lua::Userdata::checkShared<haylen::ai::Perception>(L, perception);
    lua::Userdata::pushField(L, perception, "events");
    lua::ObjectEvents& events = lua::Userdata::check<lua::ObjectEvents>(L, -1);
    const int eventsIndex = lua_gettop(L);

    // A listener may report, update or forget, which changes the events, so the dispatch reads the count it began with and stops once an update replaced them.
    const std::span<const haylen::ai::Perception::Event> current = owner->getEvents();
    const auto* first = current.data();
    const std::size_t count = current.size();
    for (std::size_t index = 0; index < count && owner->getEvents().data() == first && owner->getEvents().size() == count; ++index) {
        const haylen::ai::Perception::Event event = owner->getEvents()[index];
        if (!events.isHeard(event.change)) {
            continue;
        }

        pushRecord(L, perception, event.record);
        events.dispatch(L, event.change, 1);
    }
    lua_settop(L, eventsIndex - 1);
}

// Reports a stimulus with `report({target, sense = 'touch', team = 0, position, strength = 1})`.
int PerceptionBinding::report(lua_State* L) {
    haylen::ai::Perception& self = check(L);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kStimulusFields});
    haylen::ai::Perception::Stimulus stimulus{.target = 0, .sense = haylen::ai::Sense::Touch, .team = 0, .position = {}, .strength = 1.0F};
    lua_getfield(L, 2, "target");
    const Target target = readTarget(L, 1, -1);
    stimulus.target = target.number;
    stimulus.body = target.body;
    lua_pop(L, 1);
    fields.read("sense", stimulus.sense);
    fields.read("team", stimulus.team);
    fields.read("strength", stimulus.strength);

    lua_getfield(L, 2, "position");
    if (lua_isnil(L, -1)) {
        stimulus.position = {};
    } else if (lua::Stack::is<haylen::math::Vec2>(L, -1)) {
        const auto planar = lua::Stack::read<haylen::math::Vec2>(L, -1);
        stimulus.position = {planar.x, planar.y, 0.0F};
    } else {
        stimulus.position = lua::Stack::read<haylen::math::Vec3>(L, -1);
    }
    lua_pop(L, 1);

    self.report(stimulus);
    return 0;
}

// Advances the perception with `update(dt)` and calls the listeners of its events.
int PerceptionBinding::update(lua_State* L) {
    check(L).update(lua::Stack::read<float>(L, 2));
    dispatch(L, 1);
    return 0;
}

// Listens with `on(event, listener[, {owner}])` and returns the connection, which ends with the owner, the default owner or the perception.
int PerceptionBinding::on(lua_State* L) {
    static_cast<void>(check(L));
    lua::Userdata::pushField(L, 1, "events");
    lua::ObjectEvents& events = lua::Userdata::check<lua::ObjectEvents>(L, -1);
    lua_pop(L, 1);
    events.connect(L, 2, 1);
    return 1;
}

int PerceptionBinding::records(lua_State* L) {
    const std::span<const haylen::ai::Perception::Record> all = check(L).getRecords();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        pushRecord(L, 1, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

// Returns the record of a target with `find(target)`, or `nil`.
int PerceptionBinding::find(lua_State* L) {
    const Target target = readTarget(L, 1, 2);
    const haylen::ai::Perception& self = check(L);
    const haylen::ai::Perception::Record* record = target.body ? self.findBody(target.number) : self.find(target.number);
    if (record == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    pushRecord(L, 1, *record);
    return 1;
}

// Returns the record of the strongest stimulus with `strongest([sense])`, or `nil`.
int PerceptionBinding::strongest(lua_State* L) {
    const std::optional<haylen::ai::Sense> sense = lua_isnoneornil(L, 2) ? std::nullopt : std::optional(lua::Stack::read<haylen::ai::Sense>(L, 2));
    const haylen::ai::Perception::Record* record = check(L).findStrongest(sense);
    if (record == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    pushRecord(L, 1, *record);
    return 1;
}

int PerceptionBinding::forget(lua_State* L) {
    const Target target = readTarget(L, 1, 2);
    haylen::ai::Perception& self = check(L);
    lua::Stack::push(L, target.body ? self.forgetBody(target.number) : self.forget(target.number));
    return 1;
}

int PerceptionBinding::clear(lua_State* L) {
    check(L).clear();
    return 0;
}

int PerceptionBinding::time(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int PerceptionBinding::getSize(lua_State* L) {
    lua::Stack::push(L, check(L).getRecords().size());
    return 1;
}

int PerceptionBinding::getForgetAfter(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().forgetAfter);
    return 1;
}

int PerceptionBinding::setForgetAfter(lua_State* L) {
    haylen::ai::Perception& self = check(L);
    haylen::ai::Perception::Options options = self.getOptions();
    options.forgetAfter = lua::Stack::read<float>(L, 3);
    self.setOptions(options);
    return 0;
}

int PerceptionBinding::getMaxRecords(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().maxRecords);
    return 1;
}

int PerceptionBinding::setMaxRecords(lua_State* L) {
    haylen::ai::Perception& self = check(L);
    haylen::ai::Perception::Options options = self.getOptions();
    options.maxRecords = lua::Stack::read<std::size_t>(L, 3);
    self.setOptions(options);
    return 0;
}

void PerceptionBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&create>);
    lua_setfield(L, -2, "newPerception");
}

void PerceptionBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::ai::Perception>(L).function("report", &lua::Binding::native<&report>).function("shiftOrigin", &lua::Binding::method<&haylen::ai::Perception::shiftOrigin>).function("update", &lua::Binding::native<&update>).function("on", &lua::Binding::native<&on>).function("records", &lua::Binding::native<&records>).function("find", &lua::Binding::native<&find>).function("strongest", &lua::Binding::native<&strongest>).function("forget", &lua::Binding::native<&forget>).function("clear", &lua::Binding::native<&clear>).property("time", &lua::Binding::native<&time>).property("size", &lua::Binding::native<&getSize>).property("forgetAfter", &lua::Binding::native<&getForgetAfter>, &lua::Binding::native<&setForgetAfter>).property("maxRecords", &lua::Binding::native<&getMaxRecords>, &lua::Binding::native<&setMaxRecords>).install();
}

} // namespace haylen::lua::ai
