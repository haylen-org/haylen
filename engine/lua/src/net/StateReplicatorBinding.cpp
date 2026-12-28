#include "net/StateReplicatorBinding.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "net/Failures.hpp"
#include "net/ScriptedStateSubject.hpp"
#include "net/StateTables.hpp"

namespace haylen::lua::net {

StateReplicatorBinding::Schema::Field StateReplicatorBinding::readField(lua_State* L) {
    const lua::Options fields(L, -1, {kFieldOptions});
    Schema::Field field;
    fields.read("name", field.name);
    fields.read("kind", field.kind);
    fields.read("min", field.min);
    fields.read("max", field.max);
    fields.read("precision", field.precision);
    fields.read("maxSize", field.maxSize);
    fields.read("audience", field.audience);
    fields.read("writer", field.writer);
    fields.read("interpolate", field.interpolate);
    fields.read("snapDistance", field.snapDistance);
    fields.read("notify", field.notify);
    if (fields.push("initial")) {
        field.initial = ScriptedStateSubject::readValue(L, -1, field);
        lua_pop(L, 1);
    }

    return field;
}

StateReplicatorBinding::Schema::Type StateReplicatorBinding::readType(lua_State* L) {
    const lua::Options fields(L, -1, {kTypeOptions});
    Schema::Type type;
    fields.read("name", type.name);
    fields.read("position", type.position);
    fields.read("priority", type.priority);
    fields.read("radius", type.radius);
    if (!fields.push("fields")) {
        return type;
    }

    lua::Table::requireType(L, "fields", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, -1, place);
        lua::Table::requireItemType(L, "fields", place, LUA_TTABLE);
        type.fields.push_back(readField(L));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return type;
}

// Makes a replicator with `newStateReplicator({types = {{name = text, fields = {...}, position = text, priority = number, radius = units}}, authority = boolean, localPlayer = id, packetSize = bytes, history = states, extrapolation = steps, maxObjects = count})`.
int StateReplicatorBinding::newStateReplicator(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kOptions});
    Replicator::Options options;
    fields.read("authority", options.authority);
    fields.read("localPlayer", options.localPlayer);
    fields.read("packetSize", options.packetSize);
    fields.read("history", options.history);
    fields.read("extrapolation", options.extrapolation);
    fields.read("maxObjects", options.maxObjects);
    if (fields.push("types")) {
        lua::Table::requireType(L, "types", LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer place = 1; place <= count; ++place) {
            lua_rawgeti(L, -1, place);
            lua::Table::requireItemType(L, "types", place, LUA_TTABLE);
            options.schema.add(readType(L));
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }

    const ScriptedStateReplicator& scripted = lua::Userdata::emplace<ScriptedStateReplicator>(L, std::move(options));
    lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().watchReplicator(scripted.replicator);
    return 1;
}

StateReplicatorBinding::Replicator& StateReplicatorBinding::check(lua_State* L) {
    return *lua::Userdata::check<ScriptedStateReplicator>(L, 1).replicator;
}

std::size_t StateReplicatorBinding::findField(const Schema::Type& type, std::string_view name) {
    const std::optional<std::size_t> field = Schema::findField(type, name);
    if (!field) {
        throw std::invalid_argument(std::format("The type \"{}\" has no field \"{}\".{}", type.name, name, haylen::core::SimilarName::ask(name, type.fields, &Schema::Field::name)));
    }

    return *field;
}

std::pair<std::uint32_t, std::size_t> StateReplicatorBinding::readObjectField(lua_State* L, const Replicator& replicator) {
    const auto object = lua::Stack::read<std::uint32_t>(L, 2);
    const Schema::Type& type = replicator.getSchema().getTypes()[replicator.getType(object)];
    return {object, findField(type, lua::Stack::read<std::string_view>(L, 3))};
}

// Adds a player with `replicator:addPlayer(player, {groups = bits, bytesPerStep = bytes, objects = ids})`.
int StateReplicatorBinding::addPlayer(lua_State* L) {
    Replicator& replicator = check(L);
    const auto player = lua::Stack::read<std::uint32_t>(L, 2);
    Replicator::PlayerOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kPlayerOptions})) {
        fields->read("groups", options.groups);
        fields->read("bytesPerStep", options.bytesPerStep);
        fields->read("objects", options.objects);
    }

    replicator.addPlayer(player, options);
    return 0;
}

int StateReplicatorBinding::removePlayer(lua_State* L) {
    check(L).removePlayer(lua::Stack::read<std::uint32_t>(L, 2));
    return 0;
}

int StateReplicatorBinding::hasPlayer(lua_State* L) {
    lua::Stack::push(L, check(L).hasPlayer(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

// Moves the viewpoint of a player with `replicator:setViewpoint(player, place)`, where the place is a vector of 2D or 3D, or nil for a player that receives the objects at any distance.
int StateReplicatorBinding::setViewpoint(lua_State* L) {
    Replicator& replicator = check(L);
    const auto player = lua::Stack::read<std::uint32_t>(L, 2);
    const haylen::core::Variant place = lua::VariantConverter::read(L, 3);
    switch (place.getKind()) {
    case haylen::core::Variant::Kind::Null:
        replicator.setViewpoint(player, std::nullopt);
        return 0;
    case haylen::core::Variant::Kind::Vec2:
        replicator.setViewpoint(player, haylen::math::Vec3{place.getVec2().x, place.getVec2().y, 0.0F});
        return 0;
    default:
        replicator.setViewpoint(player, lua::Stack::read<haylen::math::Vec3>(L, 3));
        return 0;
    }
}

int StateReplicatorBinding::setPlayerGroups(lua_State* L) {
    Replicator& replicator = check(L);
    replicator.setPlayerGroups(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::uint32_t>(L, 3));
    return 0;
}

int StateReplicatorBinding::setBytesPerStep(lua_State* L) {
    Replicator& replicator = check(L);
    replicator.setBytesPerStep(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<double>(L, 3));
    return 0;
}

int StateReplicatorBinding::stats(lua_State* L) {
    const Replicator::Stats figures = check(L).getStats(lua::Stack::read<std::uint32_t>(L, 2));
    lua_createtable(L, 0, 9);
    lua::Stack::push(L, figures.sentBytes);
    lua_setfield(L, -2, "sentBytes");
    lua::Stack::push(L, figures.receivedBytes);
    lua_setfield(L, -2, "receivedBytes");
    lua::Stack::push(L, figures.sentPackets);
    lua_setfield(L, -2, "sentPackets");
    lua::Stack::push(L, figures.receivedPackets);
    lua_setfield(L, -2, "receivedPackets");
    lua::Stack::push(L, figures.rejectedPackets);
    lua_setfield(L, -2, "rejectedPackets");
    lua::Stack::push(L, figures.sentObjects);
    lua_setfield(L, -2, "sentObjects");
    lua::Stack::push(L, figures.receivedObjects);
    lua_setfield(L, -2, "receivedObjects");
    lua::Stack::push(L, figures.waitingObjects);
    lua_setfield(L, -2, "waitingObjects");
    lua::Stack::push(L, figures.roundTripSteps);
    lua_setfield(L, -2, "roundTripSteps");
    return 1;
}

// Adds an object with `replicator:addObject(type, {owner = player, groups = bits, priority = number, radius = units})` and returns its identifier.
int StateReplicatorBinding::addObject(lua_State* L) {
    Replicator& replicator = check(L);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const std::optional<std::size_t> type = replicator.getSchema().findType(name);
    if (!type) {
        throw std::invalid_argument(std::format("The state replicator has no type of objects named \"{}\".", name));
    }

    Replicator::ObjectOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kObjectOptions})) {
        fields->read("owner", options.owner);
        fields->read("groups", options.groups);
        fields->read("priority", options.priority);
        fields->read("radius", options.radius);
    }

    lua::Stack::push(L, replicator.addObject(*type, options));
    return 1;
}

int StateReplicatorBinding::removeObject(lua_State* L) {
    check(L).removeObject(lua::Stack::read<std::uint32_t>(L, 2));
    return 0;
}

// Gives the object to a player with `replicator:setOwner(object, player)`, or takes it back without one.
int StateReplicatorBinding::setOwner(lua_State* L) {
    Replicator& replicator = check(L);
    replicator.setOwner(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::optional<std::uint32_t>>(L, 3));
    return 0;
}

int StateReplicatorBinding::setGroups(lua_State* L) {
    Replicator& replicator = check(L);
    replicator.setGroups(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::uint32_t>(L, 3));
    return 0;
}

int StateReplicatorBinding::hasObject(lua_State* L) {
    lua::Stack::push(L, check(L).hasObject(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

int StateReplicatorBinding::isRelevant(lua_State* L) {
    lua::Stack::push(L, check(L).isRelevant(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::uint32_t>(L, 3)));
    return 1;
}

int StateReplicatorBinding::isConfirmed(lua_State* L) {
    lua::Stack::push(L, check(L).isConfirmed(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::uint32_t>(L, 3)));
    return 1;
}

int StateReplicatorBinding::objects(lua_State* L) {
    lua::Stack::push(L, check(L).getObjects());
    return 1;
}

int StateReplicatorBinding::type(lua_State* L) {
    const Replicator& replicator = check(L);
    lua::Stack::push(L, replicator.getSchema().getTypes()[replicator.getType(lua::Stack::read<std::uint32_t>(L, 2))].name);
    return 1;
}

int StateReplicatorBinding::owner(lua_State* L) {
    lua::Stack::push(L, check(L).getOwner(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

int StateReplicatorBinding::isWritable(lua_State* L) {
    const Replicator& replicator = check(L);
    const auto [object, field] = readObjectField(L, replicator);
    lua::Stack::push(L, replicator.isWritable(object, field));
    return 1;
}

int StateReplicatorBinding::setValue(lua_State* L) {
    Replicator& replicator = check(L);
    const auto [object, field] = readObjectField(L, replicator);
    const Schema::Field& definition = replicator.getSchema().getTypes()[replicator.getType(object)].fields[field];
    replicator.setValue(object, field, ScriptedStateSubject::readValue(L, 4, definition));
    return 0;
}

int StateReplicatorBinding::value(lua_State* L) {
    const Replicator& replicator = check(L);
    const auto [object, field] = readObjectField(L, replicator);
    lua::VariantConverter::push(L, replicator.getValue(object, field));
    return 1;
}

int StateReplicatorBinding::newestValue(lua_State* L) {
    const Replicator& replicator = check(L);
    const auto [object, field] = readObjectField(L, replicator);
    lua::VariantConverter::push(L, replicator.getNewestValue(object, field));
    return 1;
}

int StateReplicatorBinding::newestStep(lua_State* L) {
    lua::Stack::push(L, check(L).getNewestStep(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

int StateReplicatorBinding::valueAt(lua_State* L) {
    const Replicator& replicator = check(L);
    const auto [object, field] = readObjectField(L, replicator);
    lua::VariantConverter::push(L, replicator.getValueAt(object, field, lua::Stack::read<double>(L, 4)));
    return 1;
}

std::vector<std::size_t> StateReplicatorBinding::readFields(lua_State* L, const Schema::Type& type, const lua::RegisteredObjects::Object* object) {
    std::vector<std::size_t> fields;
    if (!lua_isnoneornil(L, 4)) {
        for (const std::string& name : lua::Stack::read<std::vector<std::string>>(L, 4)) {
            fields.push_back(findField(type, name));
        }

        return fields;
    }

    for (std::size_t field = 0; field < type.fields.size(); ++field) {
        if (object == nullptr || Replicator::canHold(*object->type, type.fields[field])) {
            fields.push_back(field);
        }
    }

    if (fields.empty()) {
        throw std::invalid_argument(std::format("An object of the type \"{}\" has no property that holds a field of the type \"{}\". A property holds the field with its name and its kind.", object->type->getName(), type.name));
    }

    return fields;
}

// Lets a table or an object of a registered type, such as a node, hold the fields of an object with `replicator:bind(object, target, {names})`.
int StateReplicatorBinding::bind(lua_State* L) {
    ScriptedStateReplicator& scripted = lua::Userdata::check<ScriptedStateReplicator>(L, 1);
    Replicator& replicator = *scripted.replicator;
    const auto object = lua::Stack::read<std::uint32_t>(L, 2);
    const Schema::Type& type = replicator.getSchema().getTypes()[replicator.getType(object)];
    if (lua_istable(L, 3)) {
        const std::vector<std::size_t> fields = readFields(L, type, nullptr);
        const StateTables::Scope scope(scripted.tables, L, 1);
        replicator.bind(object, std::make_unique<ScriptedStateSubject>(scripted.tables, type, 3), fields);
        return 0;
    }

    const std::optional<lua::RegisteredObjects::Object> target = lua::RegisteredObjects::find(L, 3);
    if (!target) {
        luaL_typeerror(L, 3, "table or object of a registered type, such as a node");
    }

    replicator.bind(object, *target->type, target->pointer, readFields(L, type, &*target));
    return 0;
}

int StateReplicatorBinding::unbind(lua_State* L) {
    check(L).unbind(lua::Stack::read<std::uint32_t>(L, 2));
    return 0;
}

int StateReplicatorBinding::capture(lua_State* L) {
    ScriptedStateReplicator& scripted = lua::Userdata::check<ScriptedStateReplicator>(L, 1);
    const auto step = lua::Stack::read<std::uint64_t>(L, 2);
    const StateTables::Scope scope(scripted.tables, L, 1);
    scripted.replicator->capture(step);
    return 0;
}

// Returns the next packet for a player with `replicator:write(player)`, or nil once nothing more is to send in this step.
int StateReplicatorBinding::write(lua_State* L) {
    const std::span<const std::byte> packet = check(L).write(lua::Stack::read<std::uint32_t>(L, 2));
    if (packet.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushlstring(L, reinterpret_cast<const char*>(packet.data()), packet.size());
    return 1;
}

int StateReplicatorBinding::read(lua_State* L) {
    Replicator& replicator = check(L);
    const auto player = lua::Stack::read<std::uint32_t>(L, 2);
    const std::string_view packet = lua::Stack::read<std::string_view>(L, 3);
    replicator.read(player, std::as_bytes(std::span(packet.data(), packet.size())));
    return 0;
}

void StateReplicatorBinding::pushEvent(lua_State* L, const Replicator& replicator, const Replicator::Event& event) {
    const Schema::Type& type = replicator.getSchema().getTypes()[replicator.getType(event.object)];
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, event.kind);
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, event.object);
    lua_setfield(L, -2, "object");
    lua::Stack::push(L, type.name);
    lua_setfield(L, -2, "type");
    if (event.kind == Replicator::EventKind::Changed) {
        lua::Stack::push(L, type.fields[event.field].name);
        lua_setfield(L, -2, "field");
    }

    if (event.kind == Replicator::EventKind::Removed) {
        lua::Stack::push(L, event.destroyed);
        lua_setfield(L, -2, "destroyed");
    }
}

// Shows the state of a time with `replicator:update(step)` and returns the list of what changed.
int StateReplicatorBinding::update(lua_State* L) {
    ScriptedStateReplicator& scripted = lua::Userdata::check<ScriptedStateReplicator>(L, 1);
    const auto step = lua::Stack::read<double>(L, 2);
    const StateTables::Scope scope(scripted.tables, L, 1);
    scripted.replicator->update(step);
    pushEvents(L, *scripted.replicator);
    return 1;
}

// Goes on with another authority with `replicator:changeAuthority(player)`, and returns the events as `update` does.
int StateReplicatorBinding::changeAuthority(lua_State* L) {
    ScriptedStateReplicator& scripted = lua::Userdata::check<ScriptedStateReplicator>(L, 1);
    const auto player = lua::Stack::read<std::uint32_t>(L, 2);
    const StateTables::Scope scope(scripted.tables, L, 1);
    scripted.replicator->changeAuthority(player);
    pushEvents(L, *scripted.replicator);
    return 1;
}

void StateReplicatorBinding::pushEvents(lua_State* L, const Replicator& replicator) {
    const std::span<const Replicator::Event> events = replicator.getEvents();
    lua_createtable(L, static_cast<int>(events.size()), 0);
    for (std::size_t index = 0; index < events.size(); ++index) {
        pushEvent(L, replicator, events[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int StateReplicatorBinding::getAuthority(lua_State* L) {
    lua::Stack::push(L, check(L).isAuthority());
    return 1;
}

int StateReplicatorBinding::getHash(lua_State* L) {
    lua::Stack::push(L, check(L).getSchema().getHash());
    return 1;
}

void StateReplicatorBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newStateReplicator", &lua::Binding::native<&Failures::coded<&newStateReplicator>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void StateReplicatorBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedStateReplicator> builder(L);
    builder.function("addPlayer", &lua::Binding::native<&Failures::coded<&addPlayer>>).function("removePlayer", &lua::Binding::native<&Failures::coded<&removePlayer>>).function("changeAuthority", &lua::Binding::native<&Failures::coded<&changeAuthority>>).function("hasPlayer", &lua::Binding::native<&Failures::coded<&hasPlayer>>).function("setViewpoint", &lua::Binding::native<&Failures::coded<&setViewpoint>>).function("setPlayerGroups", &lua::Binding::native<&Failures::coded<&setPlayerGroups>>).function("setBytesPerStep", &lua::Binding::native<&Failures::coded<&setBytesPerStep>>).function("stats", &lua::Binding::native<&Failures::coded<&stats>>);
    builder.function("addObject", &lua::Binding::native<&Failures::coded<&addObject>>).function("removeObject", &lua::Binding::native<&Failures::coded<&removeObject>>).function("setOwner", &lua::Binding::native<&Failures::coded<&setOwner>>).function("setGroups", &lua::Binding::native<&Failures::coded<&setGroups>>).function("hasObject", &lua::Binding::native<&Failures::coded<&hasObject>>).function("isRelevant", &lua::Binding::native<&Failures::coded<&isRelevant>>).function("isConfirmed", &lua::Binding::native<&Failures::coded<&isConfirmed>>).function("objects", &lua::Binding::native<&Failures::coded<&objects>>).function("type", &lua::Binding::native<&Failures::coded<&type>>).function("owner", &lua::Binding::native<&Failures::coded<&owner>>).function("isWritable", &lua::Binding::native<&Failures::coded<&isWritable>>);
    builder.function("setValue", &lua::Binding::native<&Failures::coded<&setValue>>).function("value", &lua::Binding::native<&Failures::coded<&value>>).function("newestValue", &lua::Binding::native<&Failures::coded<&newestValue>>).function("newestStep", &lua::Binding::native<&Failures::coded<&newestStep>>).function("valueAt", &lua::Binding::native<&Failures::coded<&valueAt>>).function("bind", &lua::Binding::native<&Failures::coded<&bind>>).function("unbind", &lua::Binding::native<&Failures::coded<&unbind>>);
    builder.function("capture", &lua::Binding::native<&Failures::coded<&capture>>).function("write", &lua::Binding::native<&Failures::coded<&write>>).function("read", &lua::Binding::native<&Failures::coded<&read>>).function("update", &lua::Binding::native<&Failures::coded<&update>>).property("authority", &lua::Binding::native<&Failures::coded<&getAuthority>>).property("hash", &lua::Binding::native<&Failures::coded<&getHash>>).install();
}

} // namespace haylen::lua::net
