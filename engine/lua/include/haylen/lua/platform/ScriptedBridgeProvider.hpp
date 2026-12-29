// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cc039d06650c4e36440412fd6bbdbc26e0e18b7c37dbf51c18cdc4191e6a523e`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BridgeClient.hpp"
#include "haylen/platform/BridgeProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Bridge` that a Lua table gives, calling the method of the table with the name of each function. The calls to the methods of plugins, their screens and their events, for code that is no script, such as a language runtime or a plugin that builds on the native part of another one. A plugin answers through `haylen.platform.BridgeHandlers` or a native part of its platform, and sends its events through `haylen.platform.NativeReplies`.
class ScriptedBridgeProvider final : public haylen::platform::BridgeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBridgeProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Bridge";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"call", "openScreen", "cancel", "listen", "removeListener"});
    }

    [[nodiscard]] HaylenHandle call(const haylen::platform::BridgeClient::Call& call, HaylenCallback answer) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("call", [&](lua_State* L) {
            pushPlatformBridgeCall(L, call);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformBridgeAnswer);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle openScreen(const haylen::platform::BridgeClient::Screen& screen, HaylenCallback answer) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("openScreen", [&](lua_State* L) {
            pushPlatformBridgeScreen(L, screen);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformBridgeAnswer);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancel(HaylenHandle call) override {
        // clang-format off
        runMethod("cancel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, call);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, event);
            haylen::lua::ContractValues::pushCallback(L, listener, &callPlatformBridgeEvent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeListener(HaylenHandle listener) override {
        // clang-format off
        runMethod("removeListener", [&](lua_State* L) {
            haylen::lua::Stack::push(L, listener);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void callPlatformBridgeAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::BridgeClient::Answer value = readPlatformBridgeAnswer(L, index, storage);
        const HaylenPlatformBridgeAnswer converted = haylen::platform::BridgeClient::Answer::toC(value);
        callback.invoke(converted.header);
    }

    static void callPlatformBridgeEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::BridgeClient::Event value = readPlatformBridgeEvent(L, index, storage);
        const HaylenPlatformBridgeEvent converted = haylen::platform::BridgeClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushBytesList(lua_State* L, std::span<const HaylenBytes> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::ContractValues::pushBytes(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformBridgeCall(lua_State* L, const haylen::platform::BridgeClient::Call& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.method);
        lua_setfield(L, -2, "method");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        haylen::lua::Stack::push(L, value.timeout);
        lua_setfield(L, -2, "timeout");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    static void pushPlatformBridgeScreen(lua_State* L, const haylen::platform::BridgeClient::Screen& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.plugin);
        lua_setfield(L, -2, "plugin");
        haylen::lua::Stack::push(L, value.screen);
        lua_setfield(L, -2, "screen");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.translucent);
        lua_setfield(L, -2, "translucent");
        haylen::lua::Stack::push(L, value.timeout);
        lua_setfield(L, -2, "timeout");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static std::span<const HaylenBytes> readBytesList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenBytes> items = storage.makeItems<HaylenBytes>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::ContractValues::readBytes(L, -1, storage)); });
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::BridgeClient::Answer readPlatformBridgeAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BridgeClient::Answer result;
        haylen::lua::ContractValues::readField(L, table, "ok", [&] { result.ok = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "buffers", [&] { result.buffers = readBytesList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "views", [&] { result.views = readViewList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::platform::BridgeClient::Event readPlatformBridgeEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BridgeClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "payload", [&] { result.payload = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "buffers", [&] { result.buffers = readBytesList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "views", [&] { result.views = readViewList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<varn_dataview* const> readViewList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<varn_dataview*> items = storage.makeItems<varn_dataview*>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::ContractValues::readView(L, -1, storage); });
        }
        return items;
    }
};

} // namespace haylen::lua::platform
