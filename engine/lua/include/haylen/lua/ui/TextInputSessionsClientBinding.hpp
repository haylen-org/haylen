// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `40936369660fd61091571718266128813315fded63129cf0b901d6dab199c6aa`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ui/ScriptedTextInputSessionProvider.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.TextInputSessions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The fields of text that plugins draw themselves, which take the text input of the platform from the fields of the GUIs while their session lasts, one at a time.
class TextInputSessionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.TextInputSessions";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"update", &update},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readPlatformTextInputField(L, 2, storage);
            const auto session = readUiTextInputSessionObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(field, session, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto session = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto field = readPlatformTextInputField(L, 3, storage);
            client.update(session, field);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto session = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(session);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::TextInputClient::Field readPlatformTextInputField(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::TextInputClient::Field result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "revision", [&] { result.revision = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "selectionStart", [&] { result.selectionStart = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectionEnd", [&] { result.selectionEnd = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectionBackward", [&] { result.selectionBackward = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bounds", [&] { result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "caret", [&] { result.caret = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "keyboard", [&] { result.keyboard = haylen::lua::Stack::read<haylen::platform::TextInputClient::Keyboard>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "returnKey", [&] { result.returnKey = haylen::lua::Stack::read<haylen::platform::TextInputClient::ReturnKey>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "capitalization", [&] { result.capitalization = haylen::lua::Stack::read<haylen::platform::TextInputClient::Capitalization>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "autocorrect", [&] { result.autocorrect = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxLength", [&] { result.maxLength = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "contentType", [&] { result.contentType = haylen::lua::Stack::read<haylen::platform::TextInputClient::ContentType>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "form", [&] { result.form = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windowStart", [&] { result.windowStart = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "choosing", [&] { result.choosing = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rowMoves", [&] { result.rowMoves = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "canUndo", [&] { result.canUndo = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "canRedo", [&] { result.canRedo = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::TextInputSessionClient readUiTextInputSessionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.TextInputSession", object)) {
            return haylen::ui::TextInputSessionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedTextInputSessionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.TextInputSession", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::TextInputSessionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.TextInputSession");
        return haylen::ui::TextInputSessionClient();
    }
};

} // namespace haylen::lua::ui
