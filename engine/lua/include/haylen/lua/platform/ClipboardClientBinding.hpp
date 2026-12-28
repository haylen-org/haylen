// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c0dcb2f0b58d1790745423d5fa0c8cc9c73d8c346b4a2924a741929d6c4c06b4`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/ClipboardClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Clipboard` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The clipboard of the system, which the app writes text to and reads text from. The runtime of a platform provides it where the platform has a clipboard that apps reach.
class ClipboardClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Clipboard";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"setText", &setText},
            {"getText", &getText},
            {"readText", &readText},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ClipboardClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.setText(text, answer);
            return 0;
        });
        // clang-format on
    }

    static int getText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ClipboardClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getText();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int readText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ClipboardClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto contents = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformClipboardContents, storage);
            storage.handCallbacks();
            client.readText(contents);
            return 0;
        });
        // clang-format on
    }

    static void pushCPlatformAnswer(lua_State* L, const void* value) {
        pushPlatformAnswer(L, haylen::core::ContractStruct::read<haylen::platform::Answer>(value));
    }

    static void pushCPlatformClipboardContents(lua_State* L, const void* value) {
        pushPlatformClipboardContents(L, haylen::core::ContractStruct::read<haylen::platform::ClipboardClient::Contents>(value));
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

    static void pushPlatformClipboardContents(lua_State* L, const haylen::platform::ClipboardClient::Contents& value) {
        lua_createtable(L, 0, 2);
        pushPlatformAnswer(L, value.answer);
        lua_setfield(L, -2, "answer");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }
};

} // namespace haylen::lua::platform
