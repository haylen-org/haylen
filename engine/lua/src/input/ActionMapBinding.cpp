#include "input/ActionMapBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "input/InputBinding.hpp"
#include "input/InputRecordingBinding.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua::input {

template <ActionMapBinding::Operation Run> int ActionMapBinding::onMap(lua_State* L) {
    return lua::Binding::guarded(L, [L] { return Run(L, lua::Userdata::check<haylen::input::ActionMap>(L, 1), 2); });
}

template <ActionMapBinding::Operation Run> int ActionMapBinding::onDefault(lua_State* L) {
    return lua::Binding::guarded(L, [L] { return Run(L, *lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getDefault(), 1); });
}

template <bool (haylen::input::ActionMap::*Read)(std::string_view) const noexcept> int ActionMapBinding::readFlag(lua_State* L, haylen::input::ActionMap& map, int first) {
    lua::Stack::push(L, (map.*Read)(lua::Stack::read<std::string_view>(L, first)));
    return 1;
}

// Reads `{keyboard, mouse, gamepad, virtual, virtualPrefix}`, where `gamepad` is an index from 1, `false` for none, or left out for every gamepad.
void ActionMapBinding::readDevices(lua_State* L, const lua::Options& fields, int index, haylen::input::ActionMap::Devices& devices) {
    fields.read("keyboard", devices.keyboard);
    fields.read("mouse", devices.mouse);
    fields.read("virtual", devices.virtualControls);
    fields.read("virtualPrefix", devices.virtualPrefix);

    const int type = lua_getfield(L, index, "gamepad");
    if (type == LUA_TBOOLEAN && lua_toboolean(L, -1) == 0) {
        devices.gamepads = haylen::input::ActionMap::Devices::Gamepads::None;
    } else if (type != LUA_TNIL) {
        int isInteger = 0;
        const lua_Integer gamepad = lua_tointegerx(L, -1, &isInteger);
        if (isInteger == 0 || gamepad < 1 || gamepad > static_cast<lua_Integer>(haylen::input::Input::kMaxGamepads)) {
            throw std::runtime_error(std::format("The \"gamepad\" of an action map must be an index from 1 to {}, or false for none.", haylen::input::Input::kMaxGamepads));
        }

        devices.gamepads = haylen::input::ActionMap::Devices::Gamepads::One;
        devices.gamepad = static_cast<std::size_t>(gamepad - 1);
    }

    lua_pop(L, 1);
}

void ActionMapBinding::pushDevices(lua_State* L, const haylen::input::ActionMap::Devices& devices) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, devices.keyboard);
    lua_setfield(L, -2, "keyboard");
    lua::Stack::push(L, devices.mouse);
    lua_setfield(L, -2, "mouse");
    lua::Stack::push(L, devices.virtualControls);
    lua_setfield(L, -2, "virtual");
    lua::Stack::push(L, devices.virtualPrefix);
    lua_setfield(L, -2, "virtualPrefix");
    if (devices.gamepads == haylen::input::ActionMap::Devices::Gamepads::One) {
        lua_pushinteger(L, static_cast<lua_Integer>(devices.gamepad + 1));
        lua_setfield(L, -2, "gamepad");
    } else if (devices.gamepads == haylen::input::ActionMap::Devices::Gamepads::None) {
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "gamepad");
    }
}

// Takes a document table or the path of a JSON file in the content folder.
int ActionMapBinding::load(lua_State* L, haylen::input::ActionMap& map, int first) {
    map.load(lua_type(L, first) == LUA_TSTRING ? *lua::Runtime::getEngine(L).getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", lua::Stack::read<std::string_view>(L, first)) : lua::JsonConverter::read(L, first));
    return 0;
}

int ActionMapBinding::save(lua_State* L, haylen::input::ActionMap& map, int) {
    lua::JsonConverter::push(L, map.save());
    return 1;
}

int ActionMapBinding::names(lua_State* L, haylen::input::ActionMap& map, int) {
    lua::Stack::push(L, map.getNames());
    return 1;
}

// Adds an action given as a table in the action map document format, or replaces the action with the same name in its place.
int ActionMapBinding::define(lua_State* L, haylen::input::ActionMap& map, int first) {
    luaL_checktype(L, first, LUA_TTABLE);
    map.define(haylen::input::ActionMap::Action::fromJson(lua::JsonConverter::read(L, first)));
    return 0;
}

int ActionMapBinding::remove(lua_State* L, haylen::input::ActionMap& map, int first) {
    map.remove(lua::Stack::read<std::string_view>(L, first));
    return 0;
}

int ActionMapBinding::clear(lua_State*, haylen::input::ActionMap& map, int) {
    map.clear();
    return 0;
}

int ActionMapBinding::definition(lua_State* L, haylen::input::ActionMap& map, int first) {
    const haylen::input::ActionMap::Action* found = map.findAction(lua::Stack::read<std::string_view>(L, first));
    if (found == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, found->toJson());
    return 1;
}

int ActionMapBinding::setPressThreshold(lua_State* L, haylen::input::ActionMap& map, int first) {
    map.setPressThreshold(lua::Stack::read<float>(L, first));
    return 0;
}

int ActionMapBinding::value(lua_State* L, haylen::input::ActionMap& map, int first) {
    lua::Stack::push(L, map.getValue(lua::Stack::read<std::string_view>(L, first)));
    return 1;
}

int ActionMapBinding::vector(lua_State* L, haylen::input::ActionMap& map, int first) {
    const haylen::math::Vec2 direction = map.getVector(lua::Stack::read<std::string_view>(L, first));
    lua::Stack::push(L, direction.x);
    lua::Stack::push(L, direction.y);
    return 2;
}

int ActionMapBinding::consumePress(lua_State* L, haylen::input::ActionMap& map, int first) {
    lua::Stack::push(L, map.consumePress(lua::Stack::read<std::string_view>(L, first)));
    return 1;
}

// Returns one integer whose bit `n - 1` is set when the action `list[n]` is down in this fixed step, for recorders and bots that keep one number per player and step.
int ActionMapBinding::stepButtons(lua_State* L, haylen::input::ActionMap& map, int first) {
    luaL_checktype(L, first, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, first));
    luaL_argcheck(L, count <= 32, first, "at most 32 actions fit in the buttons of a step");
    std::uint32_t mask = 0;
    for (lua_Integer index = 1; index <= count; ++index) {
        std::size_t length = 0;
        const char* name = lua_rawgeti(L, first, index) == LUA_TSTRING ? lua_tolstring(L, -1, &length) : nullptr;
        if (name == nullptr) {
            throw std::runtime_error(std::format("The list of the buttons of a step holds action names, and entry {} is not one.", index));
        }

        if (map.isStepDown({name, length})) {
            mask |= 1U << static_cast<unsigned>(index - 1);
        }

        lua_pop(L, 1);
    }

    lua_pushinteger(L, static_cast<lua_Integer>(mask));
    return 1;
}

// Adds a context or changes the one with the same name with `setContext(name, {priority, enabled})`, where a context left out of the options keeps the priority 0 and is enabled.
int ActionMapBinding::setContext(lua_State* L, haylen::input::ActionMap& map, int first) {
    haylen::input::ActionMap::Context context{.name = std::string(lua::Stack::read<std::string_view>(L, first))};
    if (!lua_isnoneornil(L, first + 1)) {
        luaL_checktype(L, first + 1, LUA_TTABLE);
        const lua::Options fields(L, first + 1, {kContextOptions});
        fields.read("priority", context.priority);
        fields.read("enabled", context.enabled);
    }

    map.setContext(std::move(context));
    return 0;
}

int ActionMapBinding::removeContext(lua_State* L, haylen::input::ActionMap& map, int first) {
    map.removeContext(lua::Stack::read<std::string_view>(L, first));
    return 0;
}

int ActionMapBinding::contexts(lua_State* L, haylen::input::ActionMap& map, int) {
    const std::span<const haylen::input::ActionMap::Context> list = map.getContexts();
    lua_createtable(L, static_cast<int>(list.size()), 0);
    for (std::size_t index = 0; index < list.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, list[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, list[index].priority);
        lua_setfield(L, -2, "priority");
        lua::Stack::push(L, list[index].enabled);
        lua_setfield(L, -2, "enabled");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Plays a player of a playback with `play(playback, {player})`, where the player counts from 1 and is 1 when it is left out.
int ActionMapBinding::play(lua_State* L, haylen::input::ActionMap& map, int first) {
    const std::shared_ptr<haylen::input::Playback>& playback = lua::Userdata::checkShared<haylen::input::Playback>(L, first);
    lua_Integer player = 1;
    if (!lua_isnoneornil(L, first + 1)) {
        luaL_checktype(L, first + 1, LUA_TTABLE);
        const lua::Options fields(L, first + 1, {kPlayOptions});
        fields.read("player", player);
    }

    luaL_argcheck(L, player >= 1, first + 1, "the player counts from 1");
    map.play(playback, static_cast<std::size_t>(player - 1));
    return 0;
}

int ActionMapBinding::stop(lua_State*, haylen::input::ActionMap& map, int) {
    map.stop();
    return 0;
}

// Hears the actions of the map with `on('pressed' or 'released', listener, {owner})`, in the input stage of the frame that they go down or up in. Whether the owner hears one is decided as it happens, so a scene hears it only while it takes input.
int ActionMapBinding::on(lua_State* L) {
    haylen::input::ActionMap& map = lua::Userdata::check<haylen::input::ActionMap>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<haylen::input::ActionEvent> event = haylen::core::EnumNames<haylen::input::ActionEvent>::fromName(name);
    if (!event) {
        throw std::runtime_error(std::format("The action map has no event \"{}\". Its events are \"pressed\" and \"released\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    std::shared_ptr<const lua::WeakReference> owner = listener.owner != 0 ? std::make_shared<const lua::WeakReference>(L, listener.owner) : nullptr;
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = map.on(*event, [function = listener.function, owner = std::move(owner), main](const haylen::input::ActionMap::Edge& edge) {
        deliver(*function, owner.get(), main, edge);
    }, listener.lifetime);
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

void ActionMapBinding::deliver(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::input::ActionMap::Edge& edge) {
    if (!InputBinding::isHearing(owner, L) || !function.push(L)) {
        return;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, edge.action);
    lua_setfield(L, -2, "action");
    lua::Stack::push(L, edge.value);
    lua_setfield(L, -2, "value");
    lua::Stack::push(L, edge.vector.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, edge.vector.y);
    lua_setfield(L, -2, "y");
    lua::Runtime::protectedCall(L, 1, 0);
}

// Creates a map with `newActionMap({keyboard, mouse, gamepad, virtual, virtualPrefix, actions})`, which reads every device by default and loads the document or file of `actions` when it is given.
int ActionMapBinding::newActionMap(lua_State* L) {
    haylen::input::ActionMap::Devices devices;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kDeviceOptions, kMapOptions});
        readDevices(L, fields, 1, devices);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::shared_ptr<haylen::input::ActionMap> map = engine.getService<haylen::input::ActionMaps>().create(devices);
    if (!lua_isnoneornil(L, 1) && lua_getfield(L, 1, "actions") != LUA_TNIL) {
        load(L, *map, lua_gettop(L));
    }

    lua::Userdata::emplace<haylen::input::ActionMap>(L, std::move(map));
    return 1;
}

int ActionMapBinding::actions(lua_State* L) {
    lua::Userdata::emplace<haylen::input::ActionMap>(L, lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getDefault());
    return 1;
}

int ActionMapBinding::devices(lua_State* L) {
    pushDevices(L, lua::Userdata::check<haylen::input::ActionMap>(L, 1).getDevices());
    return 1;
}

int ActionMapBinding::setDevices(lua_State* L) {
    haylen::input::ActionMap& map = lua::Userdata::check<haylen::input::ActionMap>(L, 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kDeviceOptions});
    haylen::input::ActionMap::Devices devices;
    readDevices(L, fields, 3, devices);
    map.setDevices(std::move(devices));
    return 0;
}

int ActionMapBinding::pressThreshold(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::ActionMap>(L, 1).getPressThreshold());
    return 1;
}

int ActionMapBinding::assignPressThreshold(lua_State* L) {
    lua::Userdata::check<haylen::input::ActionMap>(L, 1).setPressThreshold(lua::Stack::read<float>(L, 3));
    return 0;
}

int ActionMapBinding::facing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::ActionMap>(L, 1).getFacing());
    return 1;
}

int ActionMapBinding::setFacing(lua_State* L) {
    lua::Userdata::check<haylen::input::ActionMap>(L, 1).setFacing(luaL_checknumber(L, 3) < 0.0 ? -1 : 1);
    return 0;
}

int ActionMapBinding::frozen(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::ActionMap>(L, 1).isFrozen());
    return 1;
}

int ActionMapBinding::setFrozen(lua_State* L) {
    lua::Userdata::check<haylen::input::ActionMap>(L, 1).setFrozen(lua::Stack::read<bool>(L, 3));
    return 0;
}

int ActionMapBinding::directions(lua_State* L) {
    const std::optional<haylen::input::ActionMap::Directions>& value = lua::Userdata::check<haylen::input::ActionMap>(L, 1).getDirections();
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, value->back);
    lua_setfield(L, -2, "back");
    lua::Stack::push(L, value->forward);
    lua_setfield(L, -2, "forward");
    return 1;
}

// Takes `{back, forward}`, the names of the two actions, or `nil` for none.
int ActionMapBinding::setDirections(lua_State* L) {
    haylen::input::ActionMap& map = lua::Userdata::check<haylen::input::ActionMap>(L, 1);
    if (lua_isnil(L, 3)) {
        map.setDirections(std::nullopt);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kDirectionOptions});
    haylen::input::ActionMap::Directions value;
    fields.read("back", value.back);
    fields.read("forward", value.forward);
    map.setDirections(std::move(value));
    return 0;
}

void ActionMapBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::input::ActionMap>(L).function("load", &onMap<&load>).function("save", &onMap<&save>).function("names", &onMap<&names>).function("define", &onMap<&define>).function("remove", &onMap<&remove>).function("clear", &onMap<&clear>).function("definition", &onMap<&definition>).function("down", &onMap<&readFlag<&haylen::input::ActionMap::isDown>>).function("pressed", &onMap<&readFlag<&haylen::input::ActionMap::isPressed>>).function("released", &onMap<&readFlag<&haylen::input::ActionMap::isReleased>>).function("value", &onMap<&value>).function("vector", &onMap<&vector>).function("stepDown", &onMap<&readFlag<&haylen::input::ActionMap::isStepDown>>).function("stepPressed", &onMap<&readFlag<&haylen::input::ActionMap::isStepPressed>>).function("stepReleased", &onMap<&readFlag<&haylen::input::ActionMap::isStepReleased>>).function("consumePress", &onMap<&consumePress>).function("stepButtons", &onMap<&stepButtons>).function("setContext", &onMap<&setContext>).function("removeContext", &onMap<&removeContext>).function("contexts", &onMap<&contexts>).function("on", &lua::Binding::native<&on>).function("play", &onMap<&play>).function("stop", &onMap<&stop>).property("devices", &lua::Binding::native<&devices>, &lua::Binding::native<&setDevices>).property("pressThreshold", &lua::Binding::native<&pressThreshold>, &lua::Binding::native<&assignPressThreshold>).property("facing", &lua::Binding::native<&facing>, &lua::Binding::native<&setFacing>).property("frozen", &lua::Binding::native<&frozen>, &lua::Binding::native<&setFrozen>).property("directions", &lua::Binding::native<&directions>, &lua::Binding::native<&setDirections>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::input::ActionMap>>).install();
    lua::RegisteredObjects::add<haylen::input::ActionMap>(L);
}

void ActionMapBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newActionMap", &lua::Binding::native<&newActionMap>}, {"actions", &lua::Binding::native<&actions>}, {"loadActions", &onDefault<&load>}, {"saveActions", &onDefault<&save>}, {"actionNames", &onDefault<&names>}, {"defineAction", &onDefault<&define>}, {"removeAction", &onDefault<&remove>}, {"clearActions", &onDefault<&clear>}, {"actionDefinition", &onDefault<&definition>}, {"setPressThreshold", &onDefault<&setPressThreshold>}, {"down", &onDefault<&readFlag<&haylen::input::ActionMap::isDown>>}, {"pressed", &onDefault<&readFlag<&haylen::input::ActionMap::isPressed>>}, {"released", &onDefault<&readFlag<&haylen::input::ActionMap::isReleased>>}, {"value", &onDefault<&value>}, {"vector", &onDefault<&vector>}, {"stepDown", &onDefault<&readFlag<&haylen::input::ActionMap::isStepDown>>}, {"stepPressed", &onDefault<&readFlag<&haylen::input::ActionMap::isStepPressed>>}, {"stepReleased", &onDefault<&readFlag<&haylen::input::ActionMap::isStepReleased>>}, {"consumePress", &onDefault<&consumePress>}, {"setContext", &onDefault<&setContext>}, {"removeContext", &onDefault<&removeContext>}, {"contexts", &onDefault<&contexts>}, {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::input
