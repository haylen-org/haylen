// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `78d88813d2fb99307eadf923f89d400cd2afa55dceff8ffa31fba9b88ae4f138`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/input/ActionMapsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.ActionMaps` that a Lua table gives, calling the method of the table with the name of each function. The action maps of the app, which name its gameplay actions and bind each one to keys, buttons, axes, touch controls and the controls of devices: the default map, which the handle 0 names in every function, the maps that plugins make, and the maps of the users and of scripts. Every map reads its bindings once in the stage `haylen.stage.input`, before the frame updates, and moves what changed into the state of each fixed step. A map takes the documents of the app, as `input.loadActions` of Lua does.
class ScriptedActionMapsProvider final : public haylen::input::ActionMapsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedActionMapsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.ActionMaps";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "fromUser", "fromInstance", "getInstance", "release", "setDevices", "getDevices", "load", "loadFile", "save", "define", "getDefinition", "remove", "clear", "getNames", "setContext", "removeContext", "getContexts", "setDirections", "getDirections", "setFacing", "getFacing", "freeze", "thaw", "isFrozen", "setPressThreshold", "getPressThreshold", "getAction", "readActions", "readStepButtons", "consumePress", "play", "stop", "listen"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::input::ActionMapsClient::Devices& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushInputActionMapsDevices(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle fromUser(std::uint32_t user, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("fromUser", [&](lua_State* L) {
            haylen::lua::Stack::push(L, user);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("fromInstance", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, instance);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override {
        HaylenInstance result{};
        // clang-format off
        runMethod("getInstance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readInstance(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle map) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setDevices(HaylenHandle map, const haylen::input::ActionMapsClient::Devices& devices) override {
        // clang-format off
        runMethod("setDevices", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            pushInputActionMapsDevices(L, devices);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::input::ActionMapsClient::Devices getDevices(HaylenHandle map) override {
        results.clear();
        haylen::input::ActionMapsClient::Devices result{};
        // clang-format off
        runMethod("getDevices", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = readInputActionMapsDevices(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void load(HaylenHandle map, const haylen::core::Variant& document) override {
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::VariantConverter::push(L, document);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void loadFile(HaylenHandle map, std::string_view path) override {
        // clang-format off
        runMethod("loadFile", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, path);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& save(HaylenHandle map) override {
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            saveResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return saveResult;
    }

    void define(HaylenHandle map, const haylen::core::Variant& action) override {
        // clang-format off
        runMethod("define", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::VariantConverter::push(L, action);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& getDefinition(HaylenHandle map, std::string_view action) override {
        // clang-format off
        runMethod("getDefinition", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, action);
            callMethod(L, 2, 1);
            getDefinitionResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getDefinitionResult;
    }

    void remove(HaylenHandle map, std::string_view action) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, action);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void clear(HaylenHandle map) override {
        // clang-format off
        runMethod("clear", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void getNames(HaylenHandle map, HaylenSink names) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getNames", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::ContractValues::pushSink(L, names, &writeInputActionMapsName, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setContext(HaylenHandle map, const haylen::input::ActionMapsClient::Context& context) override {
        // clang-format off
        runMethod("setContext", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            pushInputActionMapsContext(L, context);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removeContext(HaylenHandle map, std::string_view name) override {
        // clang-format off
        runMethod("removeContext", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void getContexts(HaylenHandle map, HaylenSink contexts) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getContexts", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::ContractValues::pushSink(L, contexts, &writeInputActionMapsContext, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setDirections(HaylenHandle map, const haylen::input::ActionMapsClient::Directions& directions) override {
        // clang-format off
        runMethod("setDirections", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            pushInputActionMapsDirections(L, directions);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::input::ActionMapsClient::Directions getDirections(HaylenHandle map) override {
        results.clear();
        haylen::input::ActionMapsClient::Directions result{};
        // clang-format off
        runMethod("getDirections", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = readInputActionMapsDirections(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void setFacing(HaylenHandle map, std::int32_t facing) override {
        // clang-format off
        runMethod("setFacing", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, facing);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::int32_t getFacing(HaylenHandle map) override {
        std::int32_t result{};
        // clang-format off
        runMethod("getFacing", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::int32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void freeze(HaylenHandle map) override {
        // clang-format off
        runMethod("freeze", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void thaw(HaylenHandle map) override {
        // clang-format off
        runMethod("thaw", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isFrozen(HaylenHandle map) override {
        bool result{};
        // clang-format off
        runMethod("isFrozen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setPressThreshold(HaylenHandle map, float threshold) override {
        // clang-format off
        runMethod("setPressThreshold", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, threshold);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float getPressThreshold(HaylenHandle map) override {
        float result{};
        // clang-format off
        runMethod("getPressThreshold", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::input::ActionMapsClient::State getAction(HaylenHandle map, std::string_view action) override {
        results.clear();
        haylen::input::ActionMapsClient::State result{};
        // clang-format off
        runMethod("getAction", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, action);
            callMethod(L, 2, 1);
            result = readInputActionMapsState(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void readActions(HaylenHandle map, HaylenSink states) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("readActions", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::ContractValues::pushSink(L, states, &writeInputActionMapsState, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint32_t readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("readStepButtons", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            pushStringList(L, actions);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool consumePress(HaylenHandle map, std::string_view action) override {
        bool result{};
        // clang-format off
        runMethod("consumePress", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, action);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) override {
        // clang-format off
        runMethod("play", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, playback);
            haylen::lua::Stack::push(L, player);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void stop(HaylenHandle map) override {
        // clang-format off
        runMethod("stop", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void listen(HaylenHandle map, haylen::input::ActionEvent event, HaylenCallback heard, HaylenOwner owner) override {
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, event);
            haylen::lua::ContractValues::pushCallback(L, heard, &callInputActionMapsEdge);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

  private:
    static void callInputActionMapsEdge(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::ActionMapsClient::Edge value = readInputActionMapsEdge(L, index, storage);
        const HaylenInputActionMapsEdge converted = haylen::input::ActionMapsClient::Edge::toC(value);
        callback.invoke(converted.header);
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

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    [[nodiscard]] static haylen::input::ActionMapsClient::Edge readInputActionMapsEdge(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::Edge result;
        haylen::lua::ContractValues::readField(L, table, "map", [&] { result.map = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "event", [&] { result.event = haylen::lua::Stack::read<haylen::input::ActionEvent>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "action", [&] { result.action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "vector", [&] { result.vector = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::input::ActionMapsClient::Name readInputActionMapsName(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::Name result;
        haylen::lua::ContractValues::readField(L, table, "action", [&] { result.action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::input::ActionMapsClient::State readInputActionMapsState(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::ActionMapsClient::State result;
        haylen::lua::ContractValues::readField(L, table, "action", [&] { result.action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "down", [&] { result.down = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pressed", [&] { result.pressed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "released", [&] { result.released = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "vector", [&] { result.vector = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stepDown", [&] { result.stepDown = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stepPressed", [&] { result.stepPressed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stepReleased", [&] { result.stepReleased = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    static void writeInputActionMapsContext(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::ActionMapsClient::Context value = readInputActionMapsContext(L, index, storage);
        const HaylenInputActionMapsContext converted = haylen::input::ActionMapsClient::Context::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeInputActionMapsName(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::ActionMapsClient::Name value = readInputActionMapsName(L, index, storage);
        const HaylenInputActionMapsName converted = haylen::input::ActionMapsClient::Name::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeInputActionMapsState(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::ActionMapsClient::State value = readInputActionMapsState(L, index, storage);
        const HaylenInputActionMapsState converted = haylen::input::ActionMapsClient::State::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::core::Variant saveResult;
    haylen::core::Variant getDefinitionResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::input
