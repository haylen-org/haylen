// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4bf03c7c0e5ef660f0df8964eb4159e7c983961e904a7cd6db6333d38f9cbf60`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TextInputClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.TextInput` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The text input of the system, which edits the text field that the UI focuses, with the software keyboard and the input methods of the system, and hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, the commands of its edit menu as `textCommand` and the values that it fills into the fields of a form as `textAutofilled`. Rectangles are in framebuffer pixels and text ranges count code points. The runtime of a platform provides it where the system has a text input of its own.
class TextInputClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.TextInput";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"isNative", &isNative},
            {"edit", &edit},
            {"finish", &finish},
            {"setVisibleFields", &setVisibleFields},
            {"submitForm", &submitForm},
            {"showEditMenu", &showEditMenu},
            {"hideEditMenu", &hideEditMenu},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int isNative(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isNative();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int edit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readPlatformTextInputField(L, 2, storage);
            client.edit(field);
            return 0;
        });
        // clang-format on
    }

    static int finish(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.finish();
            return 0;
        });
        // clang-format on
    }

    static int setVisibleFields(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto fields = readPlatformTextInputFieldList(L, 2, storage);
            const auto tapSlop = haylen::lua::Stack::read<float>(L, 3);
            client.setVisibleFields(fields, tapSlop);
            return 0;
        });
        // clang-format on
    }

    static int submitForm(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto form = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.submitForm(form);
            return 0;
        });
        // clang-format on
    }

    static int showEditMenu(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto target = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            const auto commands = readPlatformTextInputEditCommandList(L, 4, storage);
            client.showEditMenu(field, target, commands);
            return 0;
        });
        // clang-format on
    }

    static int hideEditMenu(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TextInputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.hideEditMenu();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const uint32_t> readPlatformTextInputEditCommandList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = static_cast<std::uint32_t>(haylen::lua::Stack::read<haylen::platform::TextInputClient::EditCommand>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::TextInputClient::Field readPlatformTextInputField(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::TextInputClient::Field result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "revision");
        if (!lua_isnil(L, -1)) {
            result.revision = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "text");
        if (!lua_isnil(L, -1)) {
            result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionStart");
        if (!lua_isnil(L, -1)) {
            result.selectionStart = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionEnd");
        if (!lua_isnil(L, -1)) {
            result.selectionEnd = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bounds");
        if (!lua_isnil(L, -1)) {
            result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "caret");
        if (!lua_isnil(L, -1)) {
            result.caret = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "keyboard");
        if (!lua_isnil(L, -1)) {
            result.keyboard = haylen::lua::Stack::read<haylen::platform::TextInputClient::Keyboard>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "returnKey");
        if (!lua_isnil(L, -1)) {
            result.returnKey = haylen::lua::Stack::read<haylen::platform::TextInputClient::ReturnKey>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "capitalization");
        if (!lua_isnil(L, -1)) {
            result.capitalization = haylen::lua::Stack::read<haylen::platform::TextInputClient::Capitalization>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "autocorrect");
        if (!lua_isnil(L, -1)) {
            result.autocorrect = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxLength");
        if (!lua_isnil(L, -1)) {
            result.maxLength = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "contentType");
        if (!lua_isnil(L, -1)) {
            result.contentType = haylen::lua::Stack::read<haylen::platform::TextInputClient::ContentType>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "form");
        if (!lua_isnil(L, -1)) {
            result.form = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "windowStart");
        if (!lua_isnil(L, -1)) {
            result.windowStart = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "choosing");
        if (!lua_isnil(L, -1)) {
            result.choosing = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformTextInputField> readPlatformTextInputFieldList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformTextInputField> items = storage.makeItems<HaylenPlatformTextInputField>(count);
        const std::span<haylen::platform::TextInputClient::Field> values = storage.makeItems<haylen::platform::TextInputClient::Field>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformTextInputField(L, -1, storage);
            items[position] = haylen::platform::TextInputClient::Field::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
