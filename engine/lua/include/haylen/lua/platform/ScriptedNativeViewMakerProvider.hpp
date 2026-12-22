// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0764a8904b9272bd7ac68133b06177f6337fb18ebbace0fb994980e534ce15bc`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/platform/ScriptedNativeViewContentProvider.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewMakerProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.NativeViewMaker` that a Lua table gives, calling the method of the table with the name of each function. The maker of one native view of a plugin, which a plugin adds to `haylen.platform.NativeViewMakers` and which makes the content of every node that names its plugin and its view.
class ScriptedNativeViewMakerProvider final : public haylen::platform::NativeViewMakerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeViewMakerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeViewMaker";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::NativeViewContentClient make(const haylen::platform::NativeViewMakerClient::Request& request, HaylenCallback events) override {
        haylen::platform::NativeViewContentClient result{};
        // clang-format off
        runMethod("make", [&](lua_State* L) {
            pushPlatformNativeViewMakerRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformNativeViewsEvent);
            callMethod(L, 2, 1);
            result = readPlatformNativeViewContentObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  private:
    static void callPlatformNativeViewsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::NativeViewsClient::Event value = readPlatformNativeViewsEvent(L, index, storage);
        const HaylenPlatformNativeViewsEvent converted = haylen::platform::NativeViewsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushPlatformNativeViewMakerRequest(lua_State* L, const haylen::platform::NativeViewMakerClient::Request& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        haylen::lua::Stack::push(L, value.mode);
        lua_setfield(L, -2, "mode");
        haylen::lua::Stack::push(L, value.interaction);
        lua_setfield(L, -2, "interaction");
        haylen::lua::Stack::push(L, value.focusable);
        lua_setfield(L, -2, "focusable");
        haylen::lua::Stack::push(L, value.parent);
        lua_setfield(L, -2, "parent");
    }

    [[nodiscard]] static haylen::platform::NativeViewContentClient readPlatformNativeViewContentObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.NativeViewContent", object)) {
            return haylen::platform::NativeViewContentClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedNativeViewContentProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::NativeViewContentClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.NativeViewContent", true);
        return haylen::platform::NativeViewContentClient();
    }

    [[nodiscard]] static haylen::platform::NativeViewsClient::Event readPlatformNativeViewsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewsClient::Event result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::EventKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "size");
        if (!lua_isnil(L, -1)) {
            result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "data");
        if (!lua_isnil(L, -1)) {
            result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "text");
        if (!lua_isnil(L, -1)) {
            result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
