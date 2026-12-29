// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `19496c4b25252c4e3afc961a5aabc4157eab0b478cb2832455f5eb28e6434e42`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.GlyphSet` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions.
class GlyphSetClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.GlyphSet";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GlyphSetClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readInputGlyphSetRequest(L, 2, storage);
            const auto result = client.find(request);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::GlyphSetClient::Request readInputGlyphSetRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::GlyphSetClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "binding", [&] { result.binding = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "gamepad", [&] { result.gamepad = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "labels", [&] { result.labels = haylen::lua::Stack::read<haylen::platform::GamepadLabels>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gamepadName", [&] { result.gamepadName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::input
