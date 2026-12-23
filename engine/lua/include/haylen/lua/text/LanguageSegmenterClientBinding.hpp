// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7e74ec8c46408fe97b0b53a8102829bef4d34cfd3657eec38d7e605e91ac13c1`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"

namespace haylen::lua::text {

// The client of the interface `haylen.text.LanguageSegmenter` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, and either returns false to leave it as it is or writes the whole list that replaces it and returns true. Every place is an offset in bytes of the UTF-8 text, at the start of a code point.
class LanguageSegmenterClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.text.LanguageSegmenter";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"segmentScripts", &segmentScripts},
            {"segmentCharacters", &segmentCharacters},
            {"segmentLines", &segmentLines},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int segmentScripts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::text::LanguageSegmenterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto found = readTextLanguageSegmenterScriptRunList(L, 3, storage);
            const auto runs = haylen::lua::ContractValues::readSink(L, 4, &pushCTextLanguageSegmenterScriptRun, storage);
            const auto result = client.segmentScripts(text, found, runs);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int segmentCharacters(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::text::LanguageSegmenterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto found = readTextLanguageSegmenterCharacterStartList(L, 3, storage);
            const auto starts = haylen::lua::ContractValues::readSink(L, 4, &pushCTextLanguageSegmenterCharacterStart, storage);
            const auto result = client.segmentCharacters(text, found, starts);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int segmentLines(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::text::LanguageSegmenterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto found = readTextLanguageSegmenterLineBreakList(L, 4, storage);
            const auto breaks = haylen::lua::ContractValues::readSink(L, 5, &pushCTextLanguageSegmenterLineBreak, storage);
            const auto result = client.segmentLines(text, language, found, breaks);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCTextLanguageSegmenterCharacterStart(lua_State* L, const void* value) {
        pushTextLanguageSegmenterCharacterStart(L, haylen::text::LanguageSegmenterClient::CharacterStart::fromC(*static_cast<const HaylenTextLanguageSegmenterCharacterStart*>(value)));
    }

    static void pushCTextLanguageSegmenterLineBreak(lua_State* L, const void* value) {
        pushTextLanguageSegmenterLineBreak(L, haylen::text::LanguageSegmenterClient::LineBreak::fromC(*static_cast<const HaylenTextLanguageSegmenterLineBreak*>(value)));
    }

    static void pushCTextLanguageSegmenterScriptRun(lua_State* L, const void* value) {
        pushTextLanguageSegmenterScriptRun(L, haylen::text::LanguageSegmenterClient::ScriptRun::fromC(*static_cast<const HaylenTextLanguageSegmenterScriptRun*>(value)));
    }

    static void pushTextLanguageSegmenterCharacterStart(lua_State* L, const haylen::text::LanguageSegmenterClient::CharacterStart& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
    }

    static void pushTextLanguageSegmenterLineBreak(lua_State* L, const haylen::text::LanguageSegmenterClient::LineBreak& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
    }

    static void pushTextLanguageSegmenterScriptRun(lua_State* L, const haylen::text::LanguageSegmenterClient::ScriptRun& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.from);
        lua_setfield(L, -2, "from");
        haylen::lua::Stack::push(L, value.to);
        lua_setfield(L, -2, "to");
        haylen::lua::Stack::push(L, value.script);
        lua_setfield(L, -2, "script");
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::CharacterStart readTextLanguageSegmenterCharacterStart(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::CharacterStart result;
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenTextLanguageSegmenterCharacterStart> readTextLanguageSegmenterCharacterStartList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenTextLanguageSegmenterCharacterStart> items = storage.makeItems<HaylenTextLanguageSegmenterCharacterStart>(count);
        const std::span<haylen::text::LanguageSegmenterClient::CharacterStart> values = storage.makeItems<haylen::text::LanguageSegmenterClient::CharacterStart>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readTextLanguageSegmenterCharacterStart(L, -1);
            items[position] = haylen::text::LanguageSegmenterClient::CharacterStart::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::LineBreak readTextLanguageSegmenterLineBreak(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::LineBreak result;
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::text::LanguageSegmenterClient::BreakKind>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenTextLanguageSegmenterLineBreak> readTextLanguageSegmenterLineBreakList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenTextLanguageSegmenterLineBreak> items = storage.makeItems<HaylenTextLanguageSegmenterLineBreak>(count);
        const std::span<haylen::text::LanguageSegmenterClient::LineBreak> values = storage.makeItems<haylen::text::LanguageSegmenterClient::LineBreak>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readTextLanguageSegmenterLineBreak(L, -1);
            items[position] = haylen::text::LanguageSegmenterClient::LineBreak::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::ScriptRun readTextLanguageSegmenterScriptRun(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::ScriptRun result;
        lua_getfield(L, table, "from");
        if (!lua_isnil(L, -1)) {
            result.from = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "to");
        if (!lua_isnil(L, -1)) {
            result.to = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "script");
        if (!lua_isnil(L, -1)) {
            result.script = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenTextLanguageSegmenterScriptRun> readTextLanguageSegmenterScriptRunList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenTextLanguageSegmenterScriptRun> items = storage.makeItems<HaylenTextLanguageSegmenterScriptRun>(count);
        const std::span<haylen::text::LanguageSegmenterClient::ScriptRun> values = storage.makeItems<haylen::text::LanguageSegmenterClient::ScriptRun>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readTextLanguageSegmenterScriptRun(L, -1, storage);
            items[position] = haylen::text::LanguageSegmenterClient::ScriptRun::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::text
