// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2d9fe5aaa80ddb3237ac8cec01f93b6fb557e52f0f2ef4b0cbf5120d7c29247a`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/platform/ScriptedNativeOverlayProvider.hpp"
#include "haylen/lua/platform/ScriptedNativeViewProvider.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.NativeViews` that a Lua table gives, calling the method of the table with the name of each function. The native views that a GUI shows inside its `nativeView` nodes, each one a view of a plugin that the platform places where the node lies, under or over the rest of the GUI, and that follows the node in its layout, scroll, clip, opacity and transform through the frames that the engine sends it once per frame on the frame thread. The platform makes each view through the factory that the plugin added for its name, and a view that the platform cannot show in the mode of its node fails with the reason.
class ScriptedNativeViewsProvider final : public haylen::platform::NativeViewsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeViewsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeViews";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::NativeViewsClient::Stacking getStacking() noexcept override {
        haylen::platform::NativeViewsClient::Stacking result{};
        try {
            // clang-format off
            runMethod("getStacking", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::Stacking>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::NativeOverlayClient openOverlay(std::uint32_t output) override {
        haylen::platform::NativeOverlayClient result{};
        // clang-format off
        runMethod("openOverlay", [&](lua_State* L) {
            haylen::lua::Stack::push(L, output);
            callMethod(L, 1, 1);
            result = readPlatformNativeOverlayObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::platform::NativeViewClient create(HaylenCallback events, const haylen::platform::NativeViewsClient::Options& options) override {
        haylen::platform::NativeViewClient result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformNativeViewsEvent);
            pushPlatformNativeViewsOptions(L, options);
            callMethod(L, 2, 1);
            result = readPlatformNativeViewObject(L, -1, objects);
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

    static void pushPlatformNativeViewsOptions(lua_State* L, const haylen::platform::NativeViewsClient::Options& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.plugin);
        lua_setfield(L, -2, "plugin");
        haylen::lua::Stack::push(L, value.view);
        lua_setfield(L, -2, "view");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        haylen::lua::Stack::push(L, value.mode);
        lua_setfield(L, -2, "mode");
        haylen::lua::Stack::push(L, value.interaction);
        lua_setfield(L, -2, "interaction");
        haylen::lua::Stack::push(L, value.focusable);
        lua_setfield(L, -2, "focusable");
        haylen::lua::Stack::push(L, value.output);
        lua_setfield(L, -2, "output");
    }

    [[nodiscard]] static haylen::platform::NativeOverlayClient readPlatformNativeOverlayObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.NativeOverlay", object)) {
            return haylen::platform::NativeOverlayClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedNativeOverlayProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::NativeOverlayClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.NativeOverlay", true);
        return haylen::platform::NativeOverlayClient();
    }

    [[nodiscard]] static haylen::platform::NativeViewClient readPlatformNativeViewObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.NativeView", object)) {
            return haylen::platform::NativeViewClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedNativeViewProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::NativeViewClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.NativeView", true);
        return haylen::platform::NativeViewClient();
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
