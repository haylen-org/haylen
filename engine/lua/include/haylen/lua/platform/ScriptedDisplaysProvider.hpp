// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9e6934e151dba9e98f9d14af60337fa5fff822b15c79b644696fc22df4a1b506`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/DisplaysProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Displays` that a Lua table gives, calling the method of the table with the name of each function. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. A display stays across the engines of the process until its plugin removes it or its owner ends.
class ScriptedDisplaysProvider final : public haylen::platform::DisplaysProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDisplaysProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Displays";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "update", "setPresence", "postInput", "remove"});
    }

    HaylenHandle add(const haylen::platform::DisplaysClient::Description& description, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushPlatformDisplaysDescription(L, description);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void update(HaylenHandle display, const haylen::platform::DisplaysClient::Description& description) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, display);
            pushPlatformDisplaysDescription(L, description);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setPresence(HaylenHandle display, haylen::platform::DisplaysClient::Presence presence) override {
        // clang-format off
        runMethod("setPresence", [&](lua_State* L) {
            haylen::lua::Stack::push(L, display);
            haylen::lua::Stack::push(L, presence);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void postInput(HaylenHandle display, const haylen::platform::DisplaysClient::Input& input) override {
        // clang-format off
        runMethod("postInput", [&](lua_State* L) {
            haylen::lua::Stack::push(L, display);
            pushPlatformDisplaysInput(L, input);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void remove(HaylenHandle display) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, display);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformDisplaysDescription(lua_State* L, const haylen::platform::DisplaysClient::Description& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.plugin);
        lua_setfield(L, -2, "plugin");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.workArea);
        lua_setfield(L, -2, "workArea");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
        haylen::lua::Stack::push(L, value.refreshRate);
        lua_setfield(L, -2, "refreshRate");
        haylen::lua::Stack::push(L, value.headroom);
        lua_setfield(L, -2, "headroom");
        haylen::lua::Stack::push(L, value.appearance);
        lua_setfield(L, -2, "appearance");
        haylen::lua::Stack::push(L, value.surfaceKind);
        lua_setfield(L, -2, "surfaceKind");
        haylen::lua::Stack::push(L, value.surface);
        lua_setfield(L, -2, "surface");
    }

    static void pushPlatformDisplaysInput(lua_State* L, const haylen::platform::DisplaysClient::Input& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
        haylen::lua::Stack::push(L, value.precise);
        lua_setfield(L, -2, "precise");
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.key);
        lua_setfield(L, -2, "key");
    }
};

} // namespace haylen::lua::platform
