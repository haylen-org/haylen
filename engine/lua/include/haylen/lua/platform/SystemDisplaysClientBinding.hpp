// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `37f5871485659b69a7b5645c4141be3fefb3305353b4087045ddc81945f9fef4`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.SystemDisplays` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The displays of the device and where the window of the app shows among them, which the runtime of every platform provides, since every platform has at least the display that shows the app. The engine lists them with the displays that plugins add through `haylen.platform.Displays`.
class SystemDisplaysClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SystemDisplays";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getDisplays", &getDisplays},
            {"getWindowDisplayId", &getWindowDisplayId},
            {"hasUnlistedDisplays", &hasUnlistedDisplays},
            {"requestEveryScreen", &requestEveryScreen},
            {"getWindowFrame", &getWindowFrame},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getDisplays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemDisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDisplays();
            pushPlatformSystemDisplaysList(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getWindowDisplayId(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemDisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getWindowDisplayId();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hasUnlistedDisplays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemDisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hasUnlistedDisplays();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int requestEveryScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemDisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto answer = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.requestEveryScreen(answer);
            return 0;
        });
        // clang-format on
    }

    static int getWindowFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemDisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getWindowFrame();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformAnswer(lua_State* L, const void* value) {
        pushPlatformAnswer(L, haylen::core::ContractStruct::read<haylen::platform::Answer>(value));
    }

    static void pushPlatformAnswer(lua_State* L, const haylen::platform::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushPlatformAnswerRequirementList(L, value.missing);
        lua_setfield(L, -2, "missing");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushPlatformAnswerRequirement(lua_State* L, const haylen::platform::AnswerRequirement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.file);
        lua_setfield(L, -2, "file");
        haylen::lua::Stack::push(L, value.snippet);
        lua_setfield(L, -2, "snippet");
    }

    static void pushPlatformAnswerRequirementList(lua_State* L, std::span<const HaylenPlatformAnswerRequirement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAnswerRequirement(L, haylen::platform::AnswerRequirement::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformSystemDisplaysDisplay(lua_State* L, const haylen::platform::SystemDisplaysClient::Display& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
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
        haylen::lua::Stack::push(L, value.primary);
        lua_setfield(L, -2, "primary");
        pushPlatformSystemDisplaysModeList(L, value.modes);
        lua_setfield(L, -2, "modes");
    }

    static void pushPlatformSystemDisplaysDisplayList(lua_State* L, std::span<const HaylenPlatformSystemDisplaysDisplay> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformSystemDisplaysDisplay(L, haylen::platform::SystemDisplaysClient::Display::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformSystemDisplaysList(lua_State* L, const haylen::platform::SystemDisplaysClient::List& value) {
        lua_createtable(L, 0, 1);
        pushPlatformSystemDisplaysDisplayList(L, value.displays);
        lua_setfield(L, -2, "displays");
    }

    static void pushPlatformSystemDisplaysMode(lua_State* L, const haylen::platform::SystemDisplaysClient::Mode& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.refreshRate);
        lua_setfield(L, -2, "refreshRate");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
    }

    static void pushPlatformSystemDisplaysModeList(lua_State* L, std::span<const HaylenPlatformSystemDisplaysMode> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformSystemDisplaysMode(L, haylen::platform::SystemDisplaysClient::Mode::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::platform
