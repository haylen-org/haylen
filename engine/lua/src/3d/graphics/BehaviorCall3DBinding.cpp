#include "3d/graphics/BehaviorCall3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/Behavior3DBinding.hpp"
#include "3d/graphics/BehaviorValue3DConverter.hpp"
#include "3d/graphics/ScriptedBehaviorOperation3D.hpp"
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::nodes3d::BehaviorTarget3D;

void BehaviorCall3DBinding::push(lua_State* L, const std::shared_ptr<Run>& run) {
    lua::Userdata::emplace<Run>(L, run);
}

std::size_t BehaviorCall3DBinding::checkFlow(lua_State* L, const Run& run) {
    checkActive(run);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    const std::vector<std::string>& flows = run.operation.getSockets().flows;
    const auto found = std::ranges::find(flows, id);
    if (found == flows.end()) {
        throw std::invalid_argument(std::format("The behavior operation has no output flow \"{}\". Name it in the \"flows\" of the operation.", id));
    }

    return static_cast<std::size_t>(found - flows.begin());
}

// The places of a script count from 1, as its lists do.
std::int64_t& BehaviorCall3DBinding::checkState(lua_State* L, const Run& run) {
    const lua_Integer place = luaL_checkinteger(L, 2);
    const std::size_t count = run.operation.getStateCount();
    if (place < 1 || static_cast<lua_Unsigned>(place) > count) {
        throw std::invalid_argument(std::format("The behavior operation keeps {} numbers for each node, so it has no number {}. Give the count in the \"state\" of the operation, whose first number is 1.", count, place));
    }

    return run.call.getState(static_cast<std::size_t>(place - 1));
}

BehaviorTarget3D::Property BehaviorCall3DBinding::checkProperty(lua_State* L, const Run& run) {
    const auto pointer = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<BehaviorTarget3D::Property> property = run.call.getPlayer().findProperty(pointer);
    if (!property) {
        throw std::invalid_argument(std::format("The model has no property \"{}\".", pointer));
    }

    return *property;
}

void BehaviorCall3DBinding::checkActive(const Run& run) {
    if (!run.operation.isActive()) {
        throw std::logic_error("A behavior operation without \"entries\" and without a \"trigger\" only writes its outputs from its inputs. Name an entry for a node that activates flows or changes the model.");
    }
}

int BehaviorCall3DBinding::getInput(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    const std::vector<ScriptedBehaviorOperation3D::Socket>& inputs = run.operation.getSockets().inputs;
    const auto found = std::ranges::find(inputs, id, &ScriptedBehaviorOperation3D::Socket::id);
    if (found == inputs.end()) {
        throw std::invalid_argument(std::format("The behavior operation has no input \"{}\". Name it in the \"inputs\" of the operation.", id));
    }

    BehaviorValue3DConverter::push(L, run.call.getInput(static_cast<std::size_t>(found - inputs.begin())));
    return 1;
}

int BehaviorCall3DBinding::setOutput(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    const std::vector<ScriptedBehaviorOperation3D::Socket>& outputs = run.operation.getSockets().outputs;
    const auto found = std::ranges::find(outputs, id, &ScriptedBehaviorOperation3D::Socket::id);
    if (found == outputs.end()) {
        throw std::invalid_argument(std::format("The behavior operation has no output \"{}\". Name it in the \"outputs\" of the operation.", id));
    }

    run.call.setOutput(static_cast<std::size_t>(found - outputs.begin()), BehaviorValue3DConverter::read(L, 3, found->type, std::format("The output \"{}\"", id)));
    return 0;
}

int BehaviorCall3DBinding::follow(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    run.call.follow(checkFlow(L, run));
    return 0;
}

int BehaviorCall3DBinding::resume(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    checkActive(run);
    const lua_Integer step = luaL_checkinteger(L, 2);
    if (step < 1 || step > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A behavior operation resumes with a step of 1 or more, since the step 0 is the run that a flow began.");
    }

    run.call.resume(static_cast<std::uint32_t>(step));
    return 0;
}

// Returns whether the flow waits, which a duration that is negative or not finite and a graph with too many delays refuse.
int BehaviorCall3DBinding::delay(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    const std::size_t flow = checkFlow(L, run);
    lua::Stack::push(L, !run.call.getPlayer().addDelay(run.call.getNode(), luaL_checknumber(L, 3), run.call.getFlow(flow)).isNull());
    return 1;
}

int BehaviorCall3DBinding::cancelDelays(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    checkActive(run);
    run.call.getPlayer().cancelDelays(run.call.getNode());
    return 0;
}

int BehaviorCall3DBinding::getState(lua_State* L) {
    lua_pushinteger(L, checkState(L, lua::Userdata::check<Run>(L, 1)));
    return 1;
}

int BehaviorCall3DBinding::setState(lua_State* L) {
    checkState(L, lua::Userdata::check<Run>(L, 1)) = luaL_checkinteger(L, 3);
    return 0;
}

int BehaviorCall3DBinding::getProperty(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    BehaviorValue3DConverter::push(L, run.call.getPlayer().getProperty(checkProperty(L, run)));
    return 1;
}

int BehaviorCall3DBinding::setProperty(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    checkActive(run);
    const BehaviorTarget3D::Property property = checkProperty(L, run);
    const auto pointer = lua::Stack::read<std::string_view>(L, 2);
    if (!property.writable) {
        throw std::invalid_argument(std::format("The property \"{}\" of the model only tells what the model does, so nothing sets it.", pointer));
    }

    run.call.getPlayer().setProperty(property, BehaviorValue3DConverter::read(L, 3, property.type, std::format("The property \"{}\"", pointer)));
    return 0;
}

// The name of the entry that a flow reached, or nil for a trigger and for a node that only gives values.
int BehaviorCall3DBinding::getEntry(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    const std::vector<std::string>& entries = run.operation.getSockets().entries;
    if (run.entry < entries.size()) {
        lua::Stack::push(L, entries[run.entry]);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int BehaviorCall3DBinding::getStep(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Run>(L, 1).step);
    return 1;
}

int BehaviorCall3DBinding::getTime(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<Run>(L, 1).call.getPlayer().getTime());
    return 1;
}

int BehaviorCall3DBinding::getConfiguration(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<Run>(L, 1).operation.getConfiguration());
    return 1;
}

int BehaviorCall3DBinding::getBehavior(lua_State* L) {
    const Run& run = lua::Userdata::check<Run>(L, 1);
    const auto& plugin = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>();
    if (const std::optional<haylen::graphics3d::Behavior3D> behavior = plugin.findBehavior(run.call.getPlayer())) {
        Behavior3DBinding::push(L, *behavior);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

void BehaviorCall3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Run>(L)
        .function("input", &lua::Binding::native<&getInput>)
        .function("setOutput", &lua::Binding::native<&setOutput>)
        .function("follow", &lua::Binding::native<&follow>)
        .function("resume", &lua::Binding::native<&resume>)
        .function("delay", &lua::Binding::native<&delay>)
        .function("cancelDelays", &lua::Binding::native<&cancelDelays>)
        .function("state", &lua::Binding::native<&getState>)
        .function("setState", &lua::Binding::native<&setState>)
        .function("property", &lua::Binding::native<&getProperty>)
        .function("setProperty", &lua::Binding::native<&setProperty>)
        .property("entry", &lua::Binding::native<&getEntry>)
        .property("step", &lua::Binding::native<&getStep>)
        .property("time", &lua::Binding::native<&getTime>)
        .property("configuration", &lua::Binding::native<&getConfiguration>)
        .property("behavior", &lua::Binding::native<&getBehavior>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
