#include "3d/graphics/ScriptedBehaviorOperation3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/BehaviorCall3DBinding.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::graphics3d {

using haylen::nodes3d::BehaviorCall3D;
using haylen::nodes3d::BehaviorGraph3D;
using haylen::nodes3d::BehaviorGraphData3D;
using haylen::nodes3d::BehaviorSetup3D;

ScriptedBehaviorOperation3D::Script ScriptedBehaviorOperation3D::read(lua_State* L, int index, int owner, std::string_view name) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kSocketFields, kScriptFields});
    Script script{.name = std::string(name), .main = lua::Runtime::getMainThread(L)};
    script.run = lua::Owners::readFunction(L, index, "run", owner);
    script.describe = lua::Owners::readFunction(L, index, "sockets", owner);
    if (!script.run) {
        throw std::invalid_argument(std::format("The behavior operation \"{}\" needs a function in \"run\", which runs its nodes.", name));
    }

    script.sockets = readSockets(L, index, name);
    const Sockets& sockets = script.sockets;
    if (script.describe && !(sockets.inputs.empty() && sockets.outputs.empty() && sockets.entries.empty() && sockets.flows.empty())) {
        throw std::invalid_argument(std::format("The behavior operation \"{}\" gives its sockets in the function \"sockets\" or in the lists \"inputs\", \"outputs\", \"entries\" and \"flows\". Use one of the two.", name));
    }

    fields.read("state", script.stateCount);
    fields.read("trigger", script.trigger);
    return script;
}

std::unique_ptr<haylen::nodes3d::BehaviorOperation3D> ScriptedBehaviorOperation3D::make(const std::shared_ptr<const Script>& script, BehaviorSetup3D& setup) {
    haylen::core::Json configuration = haylen::core::Json::object();
    for (const auto& [key, value] : setup.getNode().configuration) {
        configuration[key] = value;
    }

    Sockets sockets = script->sockets;
    if (script->describe && !askSockets(*script, configuration, setup, sockets)) {
        return nullptr;
    }

    for (const Socket& input : sockets.inputs) {
        setup.addInput(input.id, input.type);
    }

    for (const Socket& output : sockets.outputs) {
        setup.addOutput(output.id, output.type);
    }

    for (const std::string& entry : sockets.entries) {
        setup.addEntry(entry);
    }

    for (const std::string& flow : sockets.flows) {
        setup.addFlow(flow);
    }

    setup.setStateSize(script->stateCount);
    if (script->trigger != Trigger::None) {
        setup.setTrigger(script->trigger == Trigger::Start ? BehaviorGraph3D::Trigger::Kind::Start : BehaviorGraph3D::Trigger::Kind::Tick, 0, false);
    }

    return std::make_unique<ScriptedBehaviorOperation3D>(script, std::move(sockets), std::move(configuration));
}

ScriptedBehaviorOperation3D::ScriptedBehaviorOperation3D(const std::shared_ptr<const Script>& source, Sockets declared, haylen::core::Json settings) : script(source), sockets(std::move(declared)), configuration(std::move(settings)), stateCount(source->stateCount), active(source->trigger != Trigger::None || !sockets.entries.empty()) {}

void ScriptedBehaviorOperation3D::evaluate(BehaviorCall3D& call) const {
    run(call, 0, 0);
}

// The inputs hold their values from before the run, whatever the operation changes before it reads them.
void ScriptedBehaviorOperation3D::activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const {
    call.readInputs();
    run(call, entry, step);
}

void ScriptedBehaviorOperation3D::run(BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const {
    const std::shared_ptr<const Script> current = script.lock();
    if (!current) {
        return;
    }

    const auto held = std::make_shared<BehaviorCall3DBinding::Run>(BehaviorCall3DBinding::Run{.call = call, .operation = *this, .entry = entry, .step = step});
    // clang-format off
    lua::Runtime::protectedRun(current->main, [&current, &held](lua_State* L) {
        if (current->run->push(L)) {
            BehaviorCall3DBinding::push(L, held);
            lua_call(L, 1, 0);
        }
    });
    // clang-format on
}

ScriptedBehaviorOperation3D::Sockets ScriptedBehaviorOperation3D::readSockets(lua_State* L, int index, std::string_view name) {
    Sockets sockets;
    const lua::Options fields = lua::Options::unchecked(L, index);
    sockets.inputs = readValues(L, index, "inputs", name);
    sockets.outputs = readValues(L, index, "outputs", name);
    fields.read("entries", sockets.entries);
    fields.read("flows", sockets.flows);
    return sockets;
}

std::vector<ScriptedBehaviorOperation3D::Socket> ScriptedBehaviorOperation3D::readValues(lua_State* L, int index, const char* field, std::string_view name) {
    std::vector<Socket> values;
    const lua::Options fields = lua::Options::unchecked(L, index);
    if (!fields.push(field)) {
        return values;
    }

    lua::Table::requireType(L, field, LUA_TTABLE);
    const int list = lua_gettop(L);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, list, place);
        lua::Table::requireItemType(L, field, place, LUA_TTABLE);
        const lua::Options entry(L, lua_gettop(L), {kValueFields});
        Socket socket;
        entry.read("id", socket.id);
        entry.read("type", socket.type);
        if (socket.id.empty()) {
            throw std::invalid_argument(std::format("The item {} of \"{}\" of the behavior operation \"{}\" needs an \"id\", the name of the value in the file.", place, field, name));
        }

        values.push_back(std::move(socket));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return values;
}

bool ScriptedBehaviorOperation3D::askSockets(const Script& script, const haylen::core::Json& configuration, const BehaviorSetup3D& setup, Sockets& sockets) {
    bool given = false;
    // clang-format off
    lua::Runtime::protectedRun(script.main, [&script, &configuration, &setup, &sockets, &given](lua_State* L) {
        if (!script.describe->push(L)) {
            return;
        }

        lua::JsonConverter::push(L, configuration);
        const std::vector<BehaviorGraphData3D::Input>& inputs = setup.getNode().inputs;
        lua_createtable(L, 0, static_cast<int>(inputs.size()));
        for (const BehaviorGraphData3D::Input& input : inputs) {
            lua::Stack::push(L, input.id);
            lua::Stack::push(L, setup.getInput(input.id));
            lua_rawset(L, -3);
        }

        lua_call(L, 2, 1);
        if (lua_isnil(L, -1)) {
            return;
        }

        if (!lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The function that describes the sockets of the operation \"{}\" returns a table or nil, and it returned a value of the type \"{}\".", script.name, luaL_typename(L, -1)));
        }

        const lua::Options fields(L, lua_gettop(L), {kSocketFields});
        sockets = readSockets(L, lua_gettop(L), script.name);
        given = true;
    });
    // clang-format on
    return given;
}

} // namespace haylen::lua::graphics3d
