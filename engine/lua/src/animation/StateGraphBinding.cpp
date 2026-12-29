#include "animation/StateGraphBinding.hpp"

#include <array>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation {

// A path loads the file through the asset type `stateGraph`, so every load of one file shares one graph, while a table makes a graph of its own.
int StateGraphBinding::create(lua_State* L) {
    if (lua_type(L, 1) == LUA_TSTRING) {
        const std::string_view path = lua::Stack::read<std::string_view>(L, 1);
        lua::Userdata::emplace<haylen::animation::StateGraph>(L, lua::Runtime::getEngine(L).getAssets().load<std::shared_ptr<haylen::animation::StateGraph>>("stateGraph", path));
        return 1;
    }

    const haylen::core::Json description = lua::JsonConverter::read(L, 1);
    const haylen::core::JsonReader reader = haylen::core::JsonReader::fromTable(description, "animation.newStateGraph");
    lua::Userdata::emplace<haylen::animation::StateGraph>(L, std::make_shared<haylen::animation::StateGraph>(haylen::animation::StateGraph::parse(reader)));
    return 1;
}

int StateGraphBinding::states(lua_State* L) {
    std::vector<std::string> names;
    for (const haylen::animation::StateGraph::State& entry : lua::Userdata::check<haylen::animation::StateGraph>(L, 1).getStates()) {
        names.push_back(entry.name);
    }

    lua::Stack::push(L, names);
    return 1;
}

int StateGraphBinding::parameters(lua_State* L) {
    lua_newtable(L);
    for (const haylen::animation::StateGraph::Parameter& parameter : lua::Userdata::check<haylen::animation::StateGraph>(L, 1).getParameters()) {
        lua::Stack::push(L, haylen::core::EnumNames<haylen::animation::StateGraph::Kind>::name(parameter.kind));
        lua_setfield(L, -2, parameter.name.c_str());
    }

    return 1;
}

// Plays the graph on an animation object with `graph:newPlayer(object, options)`, whose class makes the target from the object and the options, such as the sprite of an animated batch or the layer of an animator.
int StateGraphBinding::newPlayer(lua_State* L) {
    const std::shared_ptr<haylen::animation::StateGraph>& graph = lua::Userdata::checkShared<haylen::animation::StateGraph>(L, 1);
    if (luaL_getmetafield(L, 2, kTargetField) == LUA_TNIL) {
        throw std::runtime_error("A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.");
    }

    const MakeTarget make = lua::Userdata::check<TargetMaker>(L, -1).make;
    lua_pop(L, 1);
    std::shared_ptr<haylen::animation::StateGraphPlayer::Target> target = make(L, 2, 3);
    lua::Userdata::emplace<haylen::animation::StateGraphPlayer>(L, std::make_shared<haylen::animation::StateGraphPlayer>(graph, std::move(target)));

    // The player moves the object for as long as it plays, so it keeps the Lua value of the object with the listeners of its events.
    lua::Userdata::setField(L, lua_gettop(L), "object", 2);
    return 1;
}

// Sets a number, a boolean or a vector by the kind of the parameter, and `true` sets a trigger.
int StateGraphBinding::set(lua_State* L) {
    haylen::animation::StateGraphPlayer& player = lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::animation::StateGraph::Parameter* parameter = player.getGraph().findParameter(name);
    if (parameter == nullptr) {
        throw std::runtime_error(std::format("The state graph has no parameter \"{}\".", name));
    }

    switch (parameter->kind) {
    case haylen::animation::StateGraph::Kind::Number:
        player.setNumber(name, lua::Stack::read<float>(L, 3));
        break;
    case haylen::animation::StateGraph::Kind::Boolean:
        player.setBoolean(name, lua_toboolean(L, 3) != 0);
        break;
    case haylen::animation::StateGraph::Kind::Trigger:
        if (lua_toboolean(L, 3) != 0) {
            player.trigger(name);
        }

        break;
    case haylen::animation::StateGraph::Kind::Vector:
        player.setVector(name, lua::Stack::read<haylen::math::Vec2>(L, 3));
        break;
    }

    return 0;
}

int StateGraphBinding::get(lua_State* L) {
    const haylen::animation::StateGraphPlayer& player = lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::animation::StateGraph::Parameter* parameter = player.getGraph().findParameter(name);
    if (parameter == nullptr) {
        throw std::runtime_error(std::format("The state graph has no parameter \"{}\".", name));
    }

    switch (parameter->kind) {
    case haylen::animation::StateGraph::Kind::Number:
        lua::Stack::push(L, player.getNumber(name));
        break;
    case haylen::animation::StateGraph::Kind::Vector:
        lua::Stack::push(L, player.getVector(name));
        break;
    case haylen::animation::StateGraph::Kind::Boolean:
    case haylen::animation::StateGraph::Kind::Trigger:
        lua::Stack::push(L, parameter->kind == haylen::animation::StateGraph::Kind::Boolean ? player.getBoolean(name) : false);
        break;
    }

    return 1;
}

int StateGraphBinding::trigger(lua_State* L) {
    lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1).trigger(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

// The state listeners of the player run in the state of the call that moves it.
template <typename Move> void StateGraphBinding::move(lua_State* L, Move&& body) {
    haylen::animation::StateGraphPlayer& player = lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1);
    struct Restore {
        lua_State* previous;
        ~Restore() {
            moving = previous;
        }
    } restore{moving};
    moving = L;
    body(player);
}

int StateGraphBinding::update(lua_State* L) {
    const float delta = lua::Stack::read<float>(L, 2);
    move(L, [delta](haylen::animation::StateGraphPlayer& player) { player.update(delta); });
    return 0;
}

int StateGraphBinding::enter(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 2);
    move(L, [&name](haylen::animation::StateGraphPlayer& player) { player.enter(name); });
    return 0;
}

int StateGraphBinding::travel(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 2);
    move(L, [&name](haylen::animation::StateGraphPlayer& player) { player.travel(name); });
    return 0;
}

int StateGraphBinding::traveling(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1).isTraveling());
    return 1;
}

int StateGraphBinding::state(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1).getState());
    return 1;
}

int StateGraphBinding::stateTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1).getStateTime());
    return 1;
}

int StateGraphBinding::clip(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1).getClip());
    return 1;
}

void StateGraphBinding::pushArgument(lua_State* L, float seconds) {
    lua::Stack::push(L, seconds);
}

void StateGraphBinding::pushArgument(lua_State* L, const StateChange& change) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, change.from);
    lua_setfield(L, -2, "from");
    lua::Stack::push(L, change.to);
    lua_setfield(L, -2, "to");
}

// Listens with `on('stateChanged', function, {owner = owner})`, called with the table `{from, to}` of the state left and the state entered, or with `on('update', function, {owner = owner})`, called with the seconds of each update before the update reads a parameter. A listener ends with its owner, and without one it takes the default owner, or else the object itself.
int StateGraphBinding::on(lua_State* L) {
    haylen::animation::StateGraphPlayer& player = lua::Userdata::check<haylen::animation::StateGraphPlayer>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<Event> event = haylen::core::EnumNames<Event>::fromName(name);
    if (!event) {
        throw std::runtime_error(std::format("The state graph player has no event \"{}\". Its events are \"stateChanged\" and \"update\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Connection connection;
    if (event == Event::Update) {
        connection = player.updating.connect([function = listener.function, main](float seconds) { notify(*function, main, seconds); }, {.owner = listener.lifetime});
    } else {
        connection = player.stateChanged.connect([function = listener.function, main](std::string_view from, std::string_view to) { notify(*function, main, StateChange{.from = from, .to = to}); }, {.owner = listener.lifetime});
    }

    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int StateGraphBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newStateGraph", &lua::Binding::native<&create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void StateGraphBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation::StateGraph>(L).property("states", &lua::Binding::native<&states>).property("parameters", &lua::Binding::native<&parameters>).function("newPlayer", &lua::Binding::native<&newPlayer>).install();
    lua::ClassBuilder<haylen::animation::StateGraphPlayer>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).function("trigger", &lua::Binding::native<&trigger>).function("update", &lua::Binding::native<&update>).function("enter", &lua::Binding::native<&enter>).function("travel", &lua::Binding::native<&travel>).function("on", &lua::Binding::native<&on>).property("state", &lua::Binding::native<&state>).property("stateTime", &lua::Binding::native<&stateTime>).property("clip", &lua::Binding::native<&clip>).property("traveling", &lua::Binding::native<&traveling>).install();
    lua::RegisteredObjects::add<haylen::animation::StateGraph>(L);
    lua::RegisteredObjects::add<haylen::animation::StateGraphPlayer>(L);
    lua::ClassBuilder<TargetMaker>(L).install();
    lua::Binding::preload(L, "haylen.animation", &lua::Binding::native<&open>);
}

void StateGraphBinding::addTarget(lua_State* L, const char* typeName, MakeTarget make) {
    luaL_getmetatable(L, typeName);
    lua::Userdata::emplace<TargetMaker>(L, TargetMaker{.make = make});
    lua_setfield(L, -2, kTargetField);
    lua_pop(L, 1);
}

} // namespace haylen::lua::animation
