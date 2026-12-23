#include "3d/graphics/Behavior3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/BehaviorValue3DConverter.hpp"
#include "3d/graphics/Model3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/ScriptedBehaviorOperation3D.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray3D.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Behavior3D;
using haylen::graphics3d::Graphics3DPlugin;
using haylen::nodes3d::BehaviorGraphData3D;
using haylen::nodes3d::BehaviorSetup3D;
using haylen::nodes3d::BehaviorValue3D;

void Behavior3DBinding::push(lua_State* L, const Behavior3D& behavior) {
    lua::Userdata::emplace<Behavior3D>(L, behavior);
}

int Behavior3DBinding::create(lua_State* L) {
    push(L, Behavior3D(lua::Userdata::check<haylen::nodes::Component>(L, 1)));
    return 1;
}

Behavior3DBinding::Pick Behavior3DBinding::readPick(lua_State* L, int index) {
    Pick pick;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kPickFields})) {
        fields->read("controller", pick.controller);
        fields->read("layers", pick.layers);
    }

    return pick;
}

Behavior3D::Pointer Behavior3DBinding::readPointer(lua_State* L, int index) {
    Behavior3D::Pointer pointer;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kPointerFields})) {
        fields->read("controller", pointer.controller);
        fields->read("point", pointer.point);
        fields->read("origin", pointer.origin);
    }

    return pointer;
}

void Behavior3DBinding::pushPicked(lua_State* L, const std::optional<Graphics3DPlugin::PickedNode>& picked) {
    if (!picked) {
        lua_pushnil(L);
        return;
    }

    lua_createtable(L, 0, 4);
    lua::nodes::NodeBinding::pushNode(L, picked->root);
    lua_setfield(L, -2, "root");
    lua::nodes::NodeBinding::pushNode(L, picked->node);
    lua_setfield(L, -2, "node");
    lua::Stack::push(L, picked->point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, picked->distance);
    lua_setfield(L, -2, "distance");
}

int Behavior3DBinding::selectNode(lua_State* L) {
    const haylen::graphics3d::RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    const Pick pick = readPick(L, 3);
    pushPicked(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().selectNode(world, ray, pick.controller, pick.layers));
    return 1;
}

int Behavior3DBinding::hoverNode(lua_State* L) {
    const haylen::graphics3d::RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    std::optional<haylen::math::Ray3D> ray;
    if (!lua_isnoneornil(L, 2)) {
        ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    }

    const Pick pick = readPick(L, 3);
    pushPicked(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().hoverNode(world, ray, pick.controller, pick.layers));
    return 1;
}

int Behavior3DBinding::addOperation(lua_State* L) {
    const std::string extension(lua::Stack::read<std::string_view>(L, 1));
    const std::string name(lua::Stack::read<std::string_view>(L, 2));
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, lua::Options::find(L, 4, {kOwnerFields}));
    const auto script = std::make_shared<const ScriptedBehaviorOperation3D::Script>(ScriptedBehaviorOperation3D::read(L, 3, listener.owner, name));

    // clang-format off
    auto factory = [script](BehaviorSetup3D& setup) {
        return ScriptedBehaviorOperation3D::make(script, setup);
    };
    // clang-format on
    haylen::nodes3d::BehaviorOperations3D& operations = lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().getBehaviorOperations();
    lua::Owners::pushConnection(L, listener, operations.add(extension, name, std::move(factory), listener.lifetime));
    return 1;
}

int Behavior3DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Behavior3D>(L, 1).getComponent());
    return 1;
}

int Behavior3DBinding::getModel(lua_State* L) {
    Model3DBinding::push(L, lua::Userdata::check<Behavior3D>(L, 1).getModel());
    return 1;
}

int Behavior3DBinding::getGraph(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Behavior3D>(L, 1).getGraph());
    return 1;
}

int Behavior3DBinding::setGraph(lua_State* L) {
    lua::Userdata::check<Behavior3D>(L, 1).setGraph(lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

int Behavior3DBinding::isPaused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Behavior3D>(L, 1).isPaused());
    return 1;
}

int Behavior3DBinding::setPaused(lua_State* L) {
    lua::Userdata::check<Behavior3D>(L, 1).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Behavior3DBinding::getProblem(lua_State* L) {
    const std::string problem = lua::Userdata::check<Behavior3D>(L, 1).getProblem();
    if (problem.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, problem);
    }

    return 1;
}

int Behavior3DBinding::getTime(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<Behavior3D>(L, 1).getTime());
    return 1;
}

// Lists the events as `{id, sockets}`, each socket as `{id, type}`.
int Behavior3DBinding::getEvents(lua_State* L) {
    const std::span<const BehaviorGraphData3D::Event> events = lua::Userdata::check<Behavior3D>(L, 1).getEvents();
    lua_createtable(L, static_cast<int>(events.size()), 0);
    lua_Integer place = 0;
    for (const BehaviorGraphData3D::Event& event : events) {
        if (event.id.empty()) {
            continue;
        }

        lua_createtable(L, 0, 2);
        lua::Stack::push(L, event.id);
        lua_setfield(L, -2, "id");
        lua_createtable(L, static_cast<int>(event.sockets.size()), 0);
        for (std::size_t index = 0; index < event.sockets.size(); ++index) {
            const BehaviorGraphData3D::Socket& socket = event.sockets[index];
            lua_createtable(L, 0, 2);
            lua::Stack::push(L, socket.id);
            lua_setfield(L, -2, "id");
            lua::Stack::push(L, haylen::core::EnumNames<BehaviorValue3D::Type>::name(socket.value.value.type));
            lua_setfield(L, -2, "type");
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "sockets");
        lua_rawseti(L, -2, ++place);
    }

    return 1;
}

// Lists the variables as `{name, type}`.
int Behavior3DBinding::getVariables(lua_State* L) {
    const std::span<const BehaviorGraphData3D::Variable> variables = lua::Userdata::check<Behavior3D>(L, 1).getVariables();
    lua_createtable(L, static_cast<int>(variables.size()), 0);
    for (std::size_t index = 0; index < variables.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, variables[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, haylen::core::EnumNames<BehaviorValue3D::Type>::name(variables[index].value.value.type));
        lua_setfield(L, -2, "type");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

const BehaviorGraphData3D::Event& Behavior3DBinding::checkEvent(const Behavior3D& behavior, std::string_view id) {
    const std::span<const BehaviorGraphData3D::Event> events = behavior.getEvents();
    const auto found = std::ranges::find(events, id, &BehaviorGraphData3D::Event::id);
    if (!id.empty() && found != events.end()) {
        return *found;
    }

    if (const std::string problem = behavior.getProblem(); !problem.empty()) {
        throw std::logic_error(problem);
    }

    throw std::invalid_argument(std::format("The behavior graph has no event \"{}\". Pick the \"id\" of one of the \"events\" of the behavior.", id));
}

// Sends an event with `emit(id, values)`, whose values are a table by the ids of the sockets. The keys of the table stay on the Lua side for the whole call, so the ids refer to them.
int Behavior3DBinding::emit(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    const BehaviorGraphData3D::Event& event = checkEvent(behavior, id);
    std::vector<Behavior3D::Argument> arguments;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua_pushnil(L);
        while (lua_next(L, 3) != 0) {
            const std::string_view key = lua_type(L, -2) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -2) : std::string_view{};
            const auto socket = std::ranges::find(event.sockets, key, &BehaviorGraphData3D::Socket::id);
            if (lua_type(L, -2) != LUA_TSTRING || socket == event.sockets.end()) {
                throw std::invalid_argument(std::format("The event \"{}\" has no value \"{}\". Name its values by the \"id\" of its \"sockets\".", id, luaL_tolstring(L, -2, nullptr)));
            }

            arguments.push_back({.id = key, .value = BehaviorValue3DConverter::read(L, lua_gettop(L), socket->value.value.type, std::format("The value \"{}\" of the event \"{}\"", key, id))});
            lua_pop(L, 1);
        }
    }

    behavior.emit(id, arguments);
    return 0;
}

// Hears the events with the id with `on(id, listener[, {owner}])`, whose listener gets a table of the values by the ids of the sockets.
int Behavior3DBinding::on(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    std::string id(lua::Stack::read<std::string_view>(L, 2));
    static_cast<void>(checkEvent(behavior, id));
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, id = std::move(id), function = listener.function](const Behavior3D::Event& event) {
        if (event.id != id) {
            return;
        }

        lua::Runtime::runReporting(main, [main, &function, &event] {
            lua::Runtime::protectedRun(main, [&function, &event](lua_State* state) {
                if (!function->push(state)) {
                    return;
                }

                lua_createtable(state, 0, static_cast<int>(event.sockets.size()));
                for (std::size_t index = 0; index < event.sockets.size(); ++index) {
                    lua::Stack::push(state, event.sockets[index].id);
                    BehaviorValue3DConverter::push(state, event.values[index]);
                    lua_rawset(state, -3);
                }

                lua_call(state, 1, 0);
            });
        });
    };
    // clang-format on
    lua::Owners::pushConnection(L, listener, behavior.onEvent(std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

int Behavior3DBinding::getVariable(lua_State* L) {
    BehaviorValue3DConverter::push(L, lua::Userdata::check<Behavior3D>(L, 1).getVariable(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Behavior3DBinding::setVariable(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    behavior.setVariable(name, BehaviorValue3DConverter::read(L, 3, behavior.getVariable(name).type, std::format("The variable \"{}\"", name)));
    return 0;
}

int Behavior3DBinding::getProperty(lua_State* L) {
    BehaviorValue3DConverter::push(L, lua::Userdata::check<Behavior3D>(L, 1).getProperty(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Behavior3DBinding::setProperty(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    const auto pointer = lua::Stack::read<std::string_view>(L, 2);
    behavior.setProperty(pointer, BehaviorValue3DConverter::read(L, 3, behavior.getProperty(pointer).type, std::format("The property \"{}\"", pointer)));
    return 0;
}

int Behavior3DBinding::restart(lua_State* L) {
    lua::Userdata::check<Behavior3D>(L, 1).restart();
    return 0;
}

int Behavior3DBinding::select(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2);
    lua::Stack::push(L, behavior.select(node, readPointer(L, 3)));
    return 1;
}

int Behavior3DBinding::hover(lua_State* L) {
    const Behavior3D& behavior = lua::Userdata::check<Behavior3D>(L, 1);
    haylen::nodes3d::Node3D node;
    if (!lua_isnoneornil(L, 2)) {
        node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2);
    }

    lua::Stack::push(L, behavior.hover(node, readPointer(L, 3)));
    return 1;
}

void Behavior3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "behavior3d", &lua::Binding::native<&create>);
    // clang-format off
    lua::ClassBuilder<Behavior3D>(L)
        .property("component", &lua::Binding::native<&getComponent>)
        .property("model", &lua::Binding::native<&getModel>)
        .property("graph", &lua::Binding::native<&getGraph>, &lua::Binding::native<&setGraph>)
        .property("paused", &lua::Binding::native<&isPaused>, &lua::Binding::native<&setPaused>)
        .property("problem", &lua::Binding::native<&getProblem>)
        .property("time", &lua::Binding::native<&getTime>)
        .property("events", &lua::Binding::native<&getEvents>)
        .property("variables", &lua::Binding::native<&getVariables>)
        .function("emit", &lua::Binding::native<&emit>)
        .function("on", &lua::Binding::native<&on>)
        .function("variable", &lua::Binding::native<&getVariable>)
        .function("setVariable", &lua::Binding::native<&setVariable>)
        .function("property", &lua::Binding::native<&getProperty>)
        .function("setProperty", &lua::Binding::native<&setProperty>)
        .function("restart", &lua::Binding::native<&restart>)
        .function("select", &lua::Binding::native<&select>)
        .function("hover", &lua::Binding::native<&hover>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
