// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1708fc07b3d07c587478da196b32a41694e052af97b84703205c0738b74908ad`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.LanguageProvider` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A source of the language services of the code editors of a language, such as a client of the Language Server Protocol that a plugin brings: the suggestions that complete the word at the caret, the hint of a word, the signature of a call, the code actions of a selection, the edits that format the text and the diagnostics of the text. The editor asks it only for the services that its capabilities name, each request with an id, the revision of the text and the whole text, and the provider answers each request once through its callback on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one or an edit left behind and drops its answer.
class LanguageProviderClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.LanguageProvider";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"suggest", &suggest},
            {"hover", &hover},
            {"signature", &signature},
            {"findActions", &findActions},
            {"format", &format},
            {"diagnose", &diagnose},
            {"cancel", &cancel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int suggest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderSuggestionsAnswer);
            client.suggest(request, done);
            return 0;
        });
        // clang-format on
    }

    static int hover(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderHoverAnswer);
            client.hover(request, done);
            return 0;
        });
        // clang-format on
    }

    static int signature(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderSignatureAnswer);
            client.signature(request, done);
            return 0;
        });
        // clang-format on
    }

    static int findActions(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderActionsAnswer);
            client.findActions(request, done);
            return 0;
        });
        // clang-format on
    }

    static int format(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderEditsAnswer);
            client.format(request, done);
            return 0;
        });
        // clang-format on
    }

    static int diagnose(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readUiLanguageProviderRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCUiLanguageProviderDiagnosticsAnswer);
            client.diagnose(request, done);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.cancel(id);
            return 0;
        });
        // clang-format on
    }

    static void pushCUiLanguageProviderActionsAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderActionsAnswer(L, haylen::ui::LanguageProviderClient::ActionsAnswer::fromC(*static_cast<const HaylenUiLanguageProviderActionsAnswer*>(value)));
    }

    static void pushCUiLanguageProviderDiagnosticsAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderDiagnosticsAnswer(L, haylen::ui::LanguageProviderClient::DiagnosticsAnswer::fromC(*static_cast<const HaylenUiLanguageProviderDiagnosticsAnswer*>(value)));
    }

    static void pushCUiLanguageProviderEditsAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderEditsAnswer(L, haylen::ui::LanguageProviderClient::EditsAnswer::fromC(*static_cast<const HaylenUiLanguageProviderEditsAnswer*>(value)));
    }

    static void pushCUiLanguageProviderHoverAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderHoverAnswer(L, haylen::ui::LanguageProviderClient::HoverAnswer::fromC(*static_cast<const HaylenUiLanguageProviderHoverAnswer*>(value)));
    }

    static void pushCUiLanguageProviderSignatureAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderSignatureAnswer(L, haylen::ui::LanguageProviderClient::SignatureAnswer::fromC(*static_cast<const HaylenUiLanguageProviderSignatureAnswer*>(value)));
    }

    static void pushCUiLanguageProviderSuggestionsAnswer(lua_State* L, const void* value) {
        pushUiLanguageProviderSuggestionsAnswer(L, haylen::ui::LanguageProviderClient::SuggestionsAnswer::fromC(*static_cast<const HaylenUiLanguageProviderSuggestionsAnswer*>(value)));
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiLanguageProviderAction(lua_State* L, const haylen::ui::LanguageProviderClient::Action& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.title);
        lua_setfield(L, -2, "title");
        pushUiLanguageProviderEditList(L, value.edits);
        lua_setfield(L, -2, "edits");
    }

    static void pushUiLanguageProviderActionList(lua_State* L, std::span<const HaylenUiLanguageProviderAction> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiLanguageProviderAction(L, haylen::ui::LanguageProviderClient::Action::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiLanguageProviderActionsAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::ActionsAnswer& value) {
        lua_createtable(L, 0, 1);
        pushUiLanguageProviderActionList(L, value.actions);
        lua_setfield(L, -2, "actions");
    }

    static void pushUiLanguageProviderDiagnostic(lua_State* L, const haylen::ui::LanguageProviderClient::Diagnostic& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.line);
        lua_setfield(L, -2, "line");
        haylen::lua::Stack::push(L, value.from);
        lua_setfield(L, -2, "from");
        haylen::lua::Stack::push(L, value.to);
        lua_setfield(L, -2, "to");
        haylen::lua::Stack::push(L, value.severity);
        lua_setfield(L, -2, "severity");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushUiLanguageProviderDiagnosticList(lua_State* L, std::span<const HaylenUiLanguageProviderDiagnostic> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiLanguageProviderDiagnostic(L, haylen::ui::LanguageProviderClient::Diagnostic::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiLanguageProviderDiagnosticsAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::DiagnosticsAnswer& value) {
        lua_createtable(L, 0, 1);
        pushUiLanguageProviderDiagnosticList(L, value.diagnostics);
        lua_setfield(L, -2, "diagnostics");
    }

    static void pushUiLanguageProviderEdit(lua_State* L, const haylen::ui::LanguageProviderClient::Edit& value) {
        lua_createtable(L, 0, 3);
        pushUiLanguageProviderPosition(L, value.from);
        lua_setfield(L, -2, "from");
        pushUiLanguageProviderPosition(L, value.to);
        lua_setfield(L, -2, "to");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }

    static void pushUiLanguageProviderEditList(lua_State* L, std::span<const HaylenUiLanguageProviderEdit> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiLanguageProviderEdit(L, haylen::ui::LanguageProviderClient::Edit::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiLanguageProviderEditsAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::EditsAnswer& value) {
        lua_createtable(L, 0, 1);
        pushUiLanguageProviderEditList(L, value.edits);
        lua_setfield(L, -2, "edits");
    }

    static void pushUiLanguageProviderHoverAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::HoverAnswer& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        pushUiLanguageProviderPosition(L, value.from);
        lua_setfield(L, -2, "from");
        pushUiLanguageProviderPosition(L, value.to);
        lua_setfield(L, -2, "to");
    }

    static void pushUiLanguageProviderPosition(lua_State* L, const haylen::ui::LanguageProviderClient::Position& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.line);
        lua_setfield(L, -2, "line");
        haylen::lua::Stack::push(L, value.column);
        lua_setfield(L, -2, "column");
    }

    static void pushUiLanguageProviderSignatureAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::SignatureAnswer& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
        pushStringList(L, value.parameters);
        lua_setfield(L, -2, "parameters");
        haylen::lua::Stack::push(L, value.active);
        lua_setfield(L, -2, "active");
        haylen::lua::Stack::push(L, value.documentation);
        lua_setfield(L, -2, "documentation");
    }

    static void pushUiLanguageProviderSuggestion(lua_State* L, const haylen::ui::LanguageProviderClient::Suggestion& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.detail);
        lua_setfield(L, -2, "detail");
        haylen::lua::Stack::push(L, value.documentation);
        lua_setfield(L, -2, "documentation");
        haylen::lua::Stack::push(L, value.insert);
        lua_setfield(L, -2, "insert");
    }

    static void pushUiLanguageProviderSuggestionList(lua_State* L, std::span<const HaylenUiLanguageProviderSuggestion> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiLanguageProviderSuggestion(L, haylen::ui::LanguageProviderClient::Suggestion::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiLanguageProviderSuggestionsAnswer(lua_State* L, const haylen::ui::LanguageProviderClient::SuggestionsAnswer& value) {
        lua_createtable(L, 0, 1);
        pushUiLanguageProviderSuggestionList(L, value.suggestions);
        lua_setfield(L, -2, "suggestions");
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Position readUiLanguageProviderPosition(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Position result;
        lua_getfield(L, table, "line");
        if (!lua_isnil(L, -1)) {
            result.line = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "column");
        if (!lua_isnil(L, -1)) {
            result.column = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Request readUiLanguageProviderRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Request result;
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
        lua_getfield(L, table, "document");
        if (!lua_isnil(L, -1)) {
            result.document = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "language");
        if (!lua_isnil(L, -1)) {
            result.language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "text");
        if (!lua_isnil(L, -1)) {
            result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = readUiLanguageProviderPosition(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "end");
        if (!lua_isnil(L, -1)) {
            result.end = readUiLanguageProviderPosition(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "trigger");
        if (!lua_isnil(L, -1)) {
            result.trigger = haylen::lua::ContractValues::readCharacter(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
