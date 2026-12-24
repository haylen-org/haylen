// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e3880705a7f0c4f051024a011165cb163b1286461d916ceafb0dcb46eed60c70`.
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
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProviderProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.LanguageProvider` that a Lua table gives, calling the method of the table with the name of each function. A source of the language services of the code editors of a language, such as a client of the Language Server Protocol that a plugin brings: the suggestions that complete the word at the caret, the hint of a word, the signature of a call, the code actions of a selection, the edits that format the text and the diagnostics of the text. The editor asks it only for the services that its capabilities name, each request with an id, the revision of the text and the whole text, and the provider answers each request once through its callback on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one or an edit left behind and drops its answer.
class ScriptedLanguageProviderProvider final : public haylen::ui::LanguageProviderProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLanguageProviderProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.LanguageProvider";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void suggest(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("suggest", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderSuggestionsAnswer);
            callCompleting(L, "suggest", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::suggest(request, done);
        }
    }

    void hover(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("hover", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderHoverAnswer);
            callCompleting(L, "hover", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::hover(request, done);
        }
    }

    void signature(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("signature", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderSignatureAnswer);
            callCompleting(L, "signature", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::signature(request, done);
        }
    }

    void findActions(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("findActions", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderActionsAnswer);
            callCompleting(L, "findActions", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::findActions(request, done);
        }
    }

    void format(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("format", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderEditsAnswer);
            callCompleting(L, "format", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::format(request, done);
        }
    }

    void diagnose(const haylen::ui::LanguageProviderClient::Request& request, HaylenCallback done) override {
        // clang-format off
        const bool given = tryMethod("diagnose", [&](lua_State* L) {
            pushUiLanguageProviderRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, done, &callUiLanguageProviderDiagnosticsAnswer);
            callCompleting(L, "diagnose", 2);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::diagnose(request, done);
        }
    }

    void cancel(std::uint64_t id) override {
        // clang-format off
        const bool given = tryMethod("cancel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, id);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::LanguageProviderProvider::cancel(id);
        }
    }

  private:
    static void callUiLanguageProviderActionsAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::ActionsAnswer value = readUiLanguageProviderActionsAnswer(L, index, storage);
        const HaylenUiLanguageProviderActionsAnswer converted = haylen::ui::LanguageProviderClient::ActionsAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void callUiLanguageProviderDiagnosticsAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::DiagnosticsAnswer value = readUiLanguageProviderDiagnosticsAnswer(L, index, storage);
        const HaylenUiLanguageProviderDiagnosticsAnswer converted = haylen::ui::LanguageProviderClient::DiagnosticsAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void callUiLanguageProviderEditsAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::EditsAnswer value = readUiLanguageProviderEditsAnswer(L, index, storage);
        const HaylenUiLanguageProviderEditsAnswer converted = haylen::ui::LanguageProviderClient::EditsAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void callUiLanguageProviderHoverAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::HoverAnswer value = readUiLanguageProviderHoverAnswer(L, index, storage);
        const HaylenUiLanguageProviderHoverAnswer converted = haylen::ui::LanguageProviderClient::HoverAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void callUiLanguageProviderSignatureAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::SignatureAnswer value = readUiLanguageProviderSignatureAnswer(L, index, storage);
        const HaylenUiLanguageProviderSignatureAnswer converted = haylen::ui::LanguageProviderClient::SignatureAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void callUiLanguageProviderSuggestionsAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::LanguageProviderClient::SuggestionsAnswer value = readUiLanguageProviderSuggestionsAnswer(L, index, storage);
        const HaylenUiLanguageProviderSuggestionsAnswer converted = haylen::ui::LanguageProviderClient::SuggestionsAnswer::toC(value);
        callback.invoke(converted.header);
    }

    static void pushUiLanguageProviderPosition(lua_State* L, const haylen::ui::LanguageProviderClient::Position& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.line);
        lua_setfield(L, -2, "line");
        haylen::lua::Stack::push(L, value.column);
        lua_setfield(L, -2, "column");
    }

    static void pushUiLanguageProviderRequest(lua_State* L, const haylen::ui::LanguageProviderClient::Request& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.revision);
        lua_setfield(L, -2, "revision");
        haylen::lua::Stack::push(L, value.document);
        lua_setfield(L, -2, "document");
        haylen::lua::Stack::push(L, value.language);
        lua_setfield(L, -2, "language");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        pushUiLanguageProviderPosition(L, value.position);
        lua_setfield(L, -2, "position");
        pushUiLanguageProviderPosition(L, value.end);
        lua_setfield(L, -2, "end");
        haylen::lua::ContractValues::pushCharacter(L, value.trigger);
        lua_setfield(L, -2, "trigger");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Action readUiLanguageProviderAction(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Action result;
        haylen::lua::ContractValues::readField(L, table, "title", [&] { result.title = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "edits", [&] { result.edits = readUiLanguageProviderEditList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiLanguageProviderAction> readUiLanguageProviderActionList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiLanguageProviderAction> items = storage.makeItems<HaylenUiLanguageProviderAction>(count);
        const std::span<haylen::ui::LanguageProviderClient::Action> values = storage.makeItems<haylen::ui::LanguageProviderClient::Action>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiLanguageProviderAction(L, -1, storage); });
            items[position] = haylen::ui::LanguageProviderClient::Action::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::ActionsAnswer readUiLanguageProviderActionsAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::ActionsAnswer result;
        haylen::lua::ContractValues::readField(L, table, "actions", [&] { result.actions = readUiLanguageProviderActionList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Diagnostic readUiLanguageProviderDiagnostic(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Diagnostic result;
        haylen::lua::ContractValues::readField(L, table, "line", [&] { result.line = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "severity", [&] { result.severity = haylen::lua::Stack::read<haylen::ui::LanguageProviderClient::Severity>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiLanguageProviderDiagnostic> readUiLanguageProviderDiagnosticList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiLanguageProviderDiagnostic> items = storage.makeItems<HaylenUiLanguageProviderDiagnostic>(count);
        const std::span<haylen::ui::LanguageProviderClient::Diagnostic> values = storage.makeItems<haylen::ui::LanguageProviderClient::Diagnostic>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiLanguageProviderDiagnostic(L, -1, storage); });
            items[position] = haylen::ui::LanguageProviderClient::Diagnostic::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::DiagnosticsAnswer readUiLanguageProviderDiagnosticsAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::DiagnosticsAnswer result;
        haylen::lua::ContractValues::readField(L, table, "diagnostics", [&] { result.diagnostics = readUiLanguageProviderDiagnosticList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Edit readUiLanguageProviderEdit(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Edit result;
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = readUiLanguageProviderPosition(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = readUiLanguageProviderPosition(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiLanguageProviderEdit> readUiLanguageProviderEditList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiLanguageProviderEdit> items = storage.makeItems<HaylenUiLanguageProviderEdit>(count);
        const std::span<haylen::ui::LanguageProviderClient::Edit> values = storage.makeItems<haylen::ui::LanguageProviderClient::Edit>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiLanguageProviderEdit(L, -1, storage); });
            items[position] = haylen::ui::LanguageProviderClient::Edit::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::EditsAnswer readUiLanguageProviderEditsAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::EditsAnswer result;
        haylen::lua::ContractValues::readField(L, table, "edits", [&] { result.edits = readUiLanguageProviderEditList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::HoverAnswer readUiLanguageProviderHoverAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::HoverAnswer result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = readUiLanguageProviderPosition(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = readUiLanguageProviderPosition(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Position readUiLanguageProviderPosition(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Position result;
        haylen::lua::ContractValues::readField(L, table, "line", [&] { result.line = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "column", [&] { result.column = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::SignatureAnswer readUiLanguageProviderSignatureAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::SignatureAnswer result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "label", [&] { result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "parameters", [&] { result.parameters = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "active", [&] { result.active = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "documentation", [&] { result.documentation = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Suggestion readUiLanguageProviderSuggestion(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Suggestion result;
        haylen::lua::ContractValues::readField(L, table, "label", [&] { result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::ui::LanguageProviderClient::SuggestionKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "detail", [&] { result.detail = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "documentation", [&] { result.documentation = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "insert", [&] { result.insert = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiLanguageProviderSuggestion> readUiLanguageProviderSuggestionList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiLanguageProviderSuggestion> items = storage.makeItems<HaylenUiLanguageProviderSuggestion>(count);
        const std::span<haylen::ui::LanguageProviderClient::Suggestion> values = storage.makeItems<haylen::ui::LanguageProviderClient::Suggestion>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiLanguageProviderSuggestion(L, -1, storage); });
            items[position] = haylen::ui::LanguageProviderClient::Suggestion::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::SuggestionsAnswer readUiLanguageProviderSuggestionsAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::SuggestionsAnswer result;
        haylen::lua::ContractValues::readField(L, table, "suggestions", [&] { result.suggestions = readUiLanguageProviderSuggestionList(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::ui
