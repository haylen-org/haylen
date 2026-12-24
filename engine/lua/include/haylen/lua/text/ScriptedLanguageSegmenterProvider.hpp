// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f8327dfc0198832eee7e1db9fb5d10bc88960bcc6910c4e19b82fccddff5c672`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmenterProvider.hpp"

namespace haylen::lua::text {

// The provider of the interface `haylen.text.LanguageSegmenter` that a Lua table gives, calling the method of the table with the name of each function. Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, and either returns false to leave it as it is or writes the whole list that replaces it and returns true. Every place is an offset in bytes of the UTF-8 text, at the start of a code point.
class ScriptedLanguageSegmenterProvider final : public haylen::text::LanguageSegmenterProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLanguageSegmenterProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.text.LanguageSegmenter";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    // What the table at the index needs of the functions that belong together and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] static std::string_view findMissing(lua_State* L, int index) {
        if (!hasMethod(L, index, "segmentScripts") && !hasMethod(L, index, "segmentCharacters") && !hasMethod(L, index, "segmentLines")) {
            return "one of the functions \"segmentScripts\", \"segmentCharacters\" and \"segmentLines\"";
        }
        return {};
    }

    [[nodiscard]] bool segmentScripts(std::string_view text, std::span<const HaylenTextLanguageSegmenterScriptRun> found, HaylenSink runs) override {
        haylen::lua::ContractValues::Lent lent;
        bool result{};
        // clang-format off
        const bool given = tryMethod("segmentScripts", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            pushTextLanguageSegmenterScriptRunList(L, found);
            haylen::lua::ContractValues::pushSink(L, runs, &writeTextLanguageSegmenterScriptRun, lent);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::text::LanguageSegmenterProvider::segmentScripts(text, found, runs);
        }
        return result;
    }

    [[nodiscard]] bool segmentCharacters(std::string_view text, std::span<const HaylenTextLanguageSegmenterCharacterStart> found, HaylenSink starts) override {
        haylen::lua::ContractValues::Lent lent;
        bool result{};
        // clang-format off
        const bool given = tryMethod("segmentCharacters", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            pushTextLanguageSegmenterCharacterStartList(L, found);
            haylen::lua::ContractValues::pushSink(L, starts, &writeTextLanguageSegmenterCharacterStart, lent);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::text::LanguageSegmenterProvider::segmentCharacters(text, found, starts);
        }
        return result;
    }

    [[nodiscard]] bool segmentLines(std::string_view text, std::string_view language, std::span<const HaylenTextLanguageSegmenterLineBreak> found, HaylenSink breaks) override {
        haylen::lua::ContractValues::Lent lent;
        bool result{};
        // clang-format off
        const bool given = tryMethod("segmentLines", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            haylen::lua::Stack::push(L, language);
            pushTextLanguageSegmenterLineBreakList(L, found);
            haylen::lua::ContractValues::pushSink(L, breaks, &writeTextLanguageSegmenterLineBreak, lent);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::text::LanguageSegmenterProvider::segmentLines(text, language, found, breaks);
        }
        return result;
    }

  private:
    static void pushTextLanguageSegmenterCharacterStart(lua_State* L, const haylen::text::LanguageSegmenterClient::CharacterStart& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
    }

    static void pushTextLanguageSegmenterCharacterStartList(lua_State* L, std::span<const HaylenTextLanguageSegmenterCharacterStart> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushTextLanguageSegmenterCharacterStart(L, haylen::text::LanguageSegmenterClient::CharacterStart::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushTextLanguageSegmenterLineBreak(lua_State* L, const haylen::text::LanguageSegmenterClient::LineBreak& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
    }

    static void pushTextLanguageSegmenterLineBreakList(lua_State* L, std::span<const HaylenTextLanguageSegmenterLineBreak> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushTextLanguageSegmenterLineBreak(L, haylen::text::LanguageSegmenterClient::LineBreak::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushTextLanguageSegmenterScriptRunList(lua_State* L, std::span<const HaylenTextLanguageSegmenterScriptRun> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushTextLanguageSegmenterScriptRun(L, haylen::text::LanguageSegmenterClient::ScriptRun::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::CharacterStart readTextLanguageSegmenterCharacterStart(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::CharacterStart result;
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::LineBreak readTextLanguageSegmenterLineBreak(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::LineBreak result;
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::text::LanguageSegmenterClient::BreakKind>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient::ScriptRun readTextLanguageSegmenterScriptRun(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::text::LanguageSegmenterClient::ScriptRun result;
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "script", [&] { result.script = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    static void writeTextLanguageSegmenterCharacterStart(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::text::LanguageSegmenterClient::CharacterStart value = readTextLanguageSegmenterCharacterStart(L, index);
        const HaylenTextLanguageSegmenterCharacterStart converted = haylen::text::LanguageSegmenterClient::CharacterStart::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeTextLanguageSegmenterLineBreak(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::text::LanguageSegmenterClient::LineBreak value = readTextLanguageSegmenterLineBreak(L, index);
        const HaylenTextLanguageSegmenterLineBreak converted = haylen::text::LanguageSegmenterClient::LineBreak::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeTextLanguageSegmenterScriptRun(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::text::LanguageSegmenterClient::ScriptRun value = readTextLanguageSegmenterScriptRun(L, index, storage);
        const HaylenTextLanguageSegmenterScriptRun converted = haylen::text::LanguageSegmenterClient::ScriptRun::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::text
