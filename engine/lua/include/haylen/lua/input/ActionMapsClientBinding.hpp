// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ba6fdd27c0bc58c2608ded4f5974f4d3ec3250d0f4c0fcdfc11045bee4da3523`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.ActionMaps` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The action maps of the app, which name its gameplay actions and bind each one to keys, buttons, axes, touch controls and the controls of devices: the default map, which the handle 0 names in every function, the maps that plugins make, and the maps of the users and of scripts. Every map reads its bindings once in the stage `haylen.stage.input`, before the frame updates, and moves what changed into the state of each fixed step. A map takes the documents of the app, as `input.loadActions` of Lua does.
class ActionMapsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.ActionMaps";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 35> methods{{
            {"create", &create}, {"fromUser", &fromUser}, {"fromInstance", &fromInstance}, {"getInstance", &getInstance}, {"release", &release}, {"setDevices", &setDevices}, {"getDevices", &getDevices}, {"load", &load}, {"loadFile", &loadFile}, {"save", &save}, {"define", &define}, {"getDefinition", &getDefinition}, {"remove", &remove}, {"clear", &clear}, {"getNames", &getNames}, {"setContext", &setContext}, {"removeContext", &removeContext}, {"getContexts", &getContexts}, {"setDirections", &setDirections}, {"getDirections", &getDirections}, {"setFacing", &setFacing}, {"getFacing", &getFacing}, {"freeze", &freeze}, {"thaw", &thaw}, {"isFrozen", &isFrozen}, {"setPressThreshold", &setPressThreshold}, {"getPressThreshold", &getPressThreshold}, {"getAction", &getAction}, {"readActions", &readActions}, {"readStepButtons", &readStepButtons}, {"consumePress", &consumePress}, {"play", &play}, {"stop", &stop}, {"listen", &listen}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readInputActionMapsDevices(L, 3, storage);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int fromUser(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto user = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.fromUser(user, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int fromInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto instance = haylen::lua::ContractValues::readInstance(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.fromInstance(instance, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getInstance(map);
            haylen::lua::ContractValues::pushInstance(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(map);
            return 0;
        });
        // clang-format on
    }

    static int setDevices(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto devices = readInputActionMapsDevices(L, 3, storage);
            client.setDevices(map, devices);
            return 0;
        });
        // clang-format on
    }

    static int getDevices(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getDevices(map);
            pushInputActionMapsDevices(L, result);
            return 1;
        });
        // clang-format on
    }

    static int load(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto document = haylen::lua::VariantConverter::read(L, 3);
            client.load(map, document);
            return 0;
        });
        // clang-format on
    }

    static int loadFile(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.loadFile(map, path);
            return 0;
        });
        // clang-format on
    }

    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.save(map);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int define(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto action = haylen::lua::VariantConverter::read(L, 3);
            client.define(map, action);
            return 0;
        });
        // clang-format on
    }

    static int getDefinition(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getDefinition(map, action);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.remove(map, action);
            return 0;
        });
        // clang-format on
    }

    static int clear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.clear(map);
            return 0;
        });
        // clang-format on
    }

    static int getNames(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto names = haylen::lua::ContractValues::readSink(L, 3, &pushCInputActionMapsName, storage);
            client.getNames(map, names);
            return 0;
        });
        // clang-format on
    }

    static int setContext(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto context = readInputActionMapsContext(L, 3, storage);
            client.setContext(map, context);
            return 0;
        });
        // clang-format on
    }

    static int removeContext(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.removeContext(map, name);
            return 0;
        });
        // clang-format on
    }

    static int getContexts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto contexts = haylen::lua::ContractValues::readSink(L, 3, &pushCInputActionMapsContext, storage);
            client.getContexts(map, contexts);
            return 0;
        });
        // clang-format on
    }

    static int setDirections(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto directions = readInputActionMapsDirections(L, 3, storage);
            client.setDirections(map, directions);
            return 0;
        });
        // clang-format on
    }

    static int getDirections(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getDirections(map);
            pushInputActionMapsDirections(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setFacing(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto facing = haylen::lua::Stack::read<std::int32_t>(L, 3);
            client.setFacing(map, facing);
            return 0;
        });
        // clang-format on
    }

    static int getFacing(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getFacing(map);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int freeze(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.freeze(map);
            return 0;
        });
        // clang-format on
    }

    static int thaw(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.thaw(map);
            return 0;
        });
        // clang-format on
    }

    static int isFrozen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isFrozen(map);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setPressThreshold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto threshold = haylen::lua::Stack::read<float>(L, 3);
            client.setPressThreshold(map, threshold);
            return 0;
        });
        // clang-format on
    }

    static int getPressThreshold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getPressThreshold(map);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getAction(map, action);
            pushInputActionMapsState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int readActions(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto states = haylen::lua::ContractValues::readSink(L, 3, &pushCInputActionMapsState, storage);
            client.readActions(map, states);
            return 0;
        });
        // clang-format on
    }

    static int readStepButtons(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto actions = readStringList(L, 3, storage);
            const auto result = client.readStepButtons(map, actions);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int consumePress(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.consumePress(map, action);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int play(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 4);
            client.play(map, playback, player);
            return 0;
        });
        // clang-format on
    }

    static int stop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.stop(map);
            return 0;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::ActionMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto event = haylen::lua::Stack::read<haylen::input::ActionEvent>(L, 3);
            const auto heard = haylen::lua::ContractValues::readCallback(L, 4, &pushCInputActionMapsEdge, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.handCallbacks();
            client.listen(map, event, heard, owner);
            return 0;
        });
        // clang-format on
    }

    static void pushCInputActionMapsContext(lua_State* L, const void* value) {
        pushInputActionMapsContext(L, haylen::input::ActionMapsClient::Context::fromC(*static_cast<const HaylenInputActionMapsContext*>(value)));
    }

    static void pushCInputActionMapsEdge(lua_State* L, const void* value) {
        pushInputActionMapsEdge(L, haylen::input::ActionMapsClient::Edge::fromC(*static_cast<const HaylenInputActionMapsEdge*>(value)));
    }

    static void pushCInputActionMapsName(lua_State* L, const void* value) {
        pushInputActionMapsName(L, haylen::input::ActionMapsClient::Name::fromC(*static_cast<const HaylenInputActionMapsName*>(value)));
    }

    static void pushCInputActionMapsState(lua_State* L, const void* value) {
        pushInputActionMapsState(L, haylen::input::ActionMapsClient::State::fromC(*static_cast<const HaylenInputActionMapsState*>(value)));
    }

    static void pushInputActionMapsContext(lua_State* L, const haylen::input::ActionMapsClient::Context& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.priority);
        lua_setfield(L, -2, "priority");
        haylen::lua::Stack::push(L, value.enabled);
        lua_setfield(L, -2, "enabled");
    }

    static void pushInputActionMapsDevices(lua_State* L, const haylen::input::ActionMapsClient::Devices& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.keyboard);
        lua_setfield(L, -2, "keyboard");
        haylen::lua::Stack::push(L, value.mouse);
        lua_setfield(L, -2, "mouse");
        haylen::lua::Stack::push(L, value.gamepads);
        lua_setfield(L, -2, "gamepads");
        haylen::lua::Stack::push(L, value.gamepad);
        lua_setfield(L, -2, "gamepad");
        haylen::lua::Stack::push(L, value.virtualControls);
        lua_setfield(L, -2, "virtualControls");
        haylen::lua::Stack::push(L, value.virtualPrefix);
        lua_setfield(L, -2, "virtualPrefix");
    }

    static void pushInputActionMapsDirections(lua_State* L, const haylen::input::ActionMapsClient::Directions& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.back);
        lua_setfield(L, -2, "back");
        haylen::lua::Stack::push(L, value.forward);
        lua_setfield(L, -2, "forward");
    }

    static void pushInputActionMapsEdge(lua_State* L, const haylen::input::ActionMapsClient::Edge& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.map);
        lua_setfield(L, -2, "map");
        haylen::lua::Stack::push(L, value.event);
        lua_setfield(L, -2, "event");
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.vector);
        lua_setfield(L, -2, "vector");
    }

    static void pushInputActionMapsName(lua_State* L, const haylen::input::ActionMapsClient::Name& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
    }

    static void pushInputActionMapsState(lua_State* L, const haylen::input::ActionMapsClient::State& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.pressed);
        lua_setfield(L, -2, "pressed");
        haylen::lua::Stack::push(L, value.released);
        lua_setfield(L, -2, "released");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.vector);
        lua_setfield(L, -2, "vector");
        haylen::lua::Stack::push(L, value.stepDown);
        lua_setfield(L, -2, "stepDown");
        haylen::lua::Stack::push(L, value.stepPressed);
        lua_setfield(L, -2, "stepPressed");
        haylen::lua::Stack::push(L, value.stepReleased);
        lua_setfield(L, -2, "stepReleased");
    }

    [[nodiscard]] static haylen::input::ActionMapsClient::Context readInputActionMapsContext(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::Context result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "priority", [&] { result.priority = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "enabled", [&] { result.enabled = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::input::ActionMapsClient::Devices readInputActionMapsDevices(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::Devices result;
        haylen::lua::ContractValues::readField(L, table, "keyboard", [&] { result.keyboard = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mouse", [&] { result.mouse = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gamepads", [&] { result.gamepads = haylen::lua::Stack::read<haylen::input::ActionMapsClient::Gamepads>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gamepad", [&] { result.gamepad = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "virtualControls", [&] { result.virtualControls = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "virtualPrefix", [&] { result.virtualPrefix = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::input::ActionMapsClient::Directions readInputActionMapsDirections(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::Directions result;
        haylen::lua::ContractValues::readField(L, table, "back", [&] { result.back = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "forward", [&] { result.forward = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::input
