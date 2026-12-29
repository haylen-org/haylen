// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bf4c8048611709fe6a56518a8f7f3238eb0be2e69a42d44ff94df5011250195c`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"
#include "haylen/ui/TextInputSessionsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.TextInputSessions` that a Lua table gives, calling the method of the table with the name of each function. The fields of text that plugins draw themselves, which take the text input of the platform from the fields of the GUIs while their session lasts, one at a time.
class ScriptedTextInputSessionsProvider final : public haylen::ui::TextInputSessionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTextInputSessionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.TextInputSessions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "update", "remove"});
    }

    HaylenHandle add(const haylen::platform::TextInputClient::Field& field, haylen::ui::TextInputSessionClient session, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushPlatformTextInputField(L, field);
            haylen::lua::ContractValues::pushObject(L, session.getObject(), "haylen.ui.TextInputSession", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void update(HaylenHandle session, const haylen::platform::TextInputClient::Field& field) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, session);
            pushPlatformTextInputField(L, field);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void remove(HaylenHandle session) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, session);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformTextInputField(lua_State* L, const haylen::platform::TextInputClient::Field& value) {
        lua_createtable(L, 0, 20);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.revision);
        lua_setfield(L, -2, "revision");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        haylen::lua::Stack::push(L, value.selectionStart);
        lua_setfield(L, -2, "selectionStart");
        haylen::lua::Stack::push(L, value.selectionEnd);
        lua_setfield(L, -2, "selectionEnd");
        haylen::lua::Stack::push(L, value.selectionBackward);
        lua_setfield(L, -2, "selectionBackward");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.caret);
        lua_setfield(L, -2, "caret");
        haylen::lua::Stack::push(L, value.keyboard);
        lua_setfield(L, -2, "keyboard");
        haylen::lua::Stack::push(L, value.returnKey);
        lua_setfield(L, -2, "returnKey");
        haylen::lua::Stack::push(L, value.capitalization);
        lua_setfield(L, -2, "capitalization");
        haylen::lua::Stack::push(L, value.autocorrect);
        lua_setfield(L, -2, "autocorrect");
        haylen::lua::Stack::push(L, value.maxLength);
        lua_setfield(L, -2, "maxLength");
        haylen::lua::Stack::push(L, value.contentType);
        lua_setfield(L, -2, "contentType");
        haylen::lua::Stack::push(L, value.form);
        lua_setfield(L, -2, "form");
        haylen::lua::Stack::push(L, value.windowStart);
        lua_setfield(L, -2, "windowStart");
        haylen::lua::Stack::push(L, value.choosing);
        lua_setfield(L, -2, "choosing");
        haylen::lua::Stack::push(L, value.rowMoves);
        lua_setfield(L, -2, "rowMoves");
        haylen::lua::Stack::push(L, value.canUndo);
        lua_setfield(L, -2, "canUndo");
        haylen::lua::Stack::push(L, value.canRedo);
        lua_setfield(L, -2, "canRedo");
    }
};

} // namespace haylen::lua::ui
