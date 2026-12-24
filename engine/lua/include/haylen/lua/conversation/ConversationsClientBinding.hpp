// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ab98b2a7c8be374dba5a34b97fa94864e0ec7a35ac21fc8ce398e8f84ef24f18`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/conversation/ConversationsClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The client of the service `haylen.conversation.Conversations` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The walks through conversations, each one read from the text of a `.conversation` document and ended by `release` or the end of its owner.
class ConversationsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.conversation.Conversations";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 16> methods{{
            {"create", &create},
            {"restore", &restore},
            {"release", &release},
            {"getLine", &getLine},
            {"getChoices", &getChoices},
            {"isFinished", &isFinished},
            {"getNodeName", &getNodeName},
            {"getVisits", &getVisits},
            {"advance", &advance},
            {"choose", &choose},
            {"refreshChoices", &refreshChoices},
            {"getVariable", &getVariable},
            {"setVariable", &setVariable},
            {"takeCommands", &takeCommands},
            {"save", &save},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto document = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto options = readConversationConversationsOptions(L, 5);
            const auto result = client.create(document, node, owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int restore(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto document = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto saved = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.restore(document, saved, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(walk);
            return 0;
        });
        // clang-format on
    }

    static int getLine(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getLine(walk);
            pushConversationConversationsLine(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getChoices(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto choices = haylen::lua::ContractValues::readSink(L, 3, &pushCConversationConversationsChoice, storage);
            client.getChoices(walk, choices);
            return 0;
        });
        // clang-format on
    }

    static int isFinished(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isFinished(walk);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getNodeName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getNodeName(walk);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getVisits(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getVisits(walk, node);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int advance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.advance(walk);
            return 0;
        });
        // clang-format on
    }

    static int choose(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto place = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            client.choose(walk, place);
            return 0;
        });
        // clang-format on
    }

    static int refreshChoices(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.refreshChoices(walk);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getVariable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getVariable(walk, name);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setVariable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto value = haylen::lua::VariantConverter::read(L, 4);
            client.setVariable(walk, name, value);
            return 0;
        });
        // clang-format on
    }

    static int takeCommands(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto commands = haylen::lua::ContractValues::readSink(L, 3, &pushCConversationConversationsCommand, storage);
            client.takeCommands(walk, commands);
            return 0;
        });
        // clang-format on
    }

    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::ConversationsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto walk = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.save(walk);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCConversationConversationsChoice(lua_State* L, const void* value) {
        pushConversationConversationsChoice(L, haylen::conversation::ConversationsClient::Choice::fromC(*static_cast<const HaylenConversationConversationsChoice*>(value)));
    }

    static void pushCConversationConversationsCommand(lua_State* L, const void* value) {
        pushConversationConversationsCommand(L, haylen::conversation::ConversationsClient::Command::fromC(*static_cast<const HaylenConversationConversationsCommand*>(value)));
    }

    static void pushConversationConversationsChoice(lua_State* L, const haylen::conversation::ConversationsClient::Choice& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }

    static void pushConversationConversationsCommand(lua_State* L, const haylen::conversation::ConversationsClient::Command& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::VariantConverter::push(L, value.arguments);
        lua_setfield(L, -2, "arguments");
    }

    static void pushConversationConversationsLine(lua_State* L, const haylen::conversation::ConversationsClient::Line& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.speaker);
        lua_setfield(L, -2, "speaker");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        pushStringList(L, value.tags);
        lua_setfield(L, -2, "tags");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::conversation::ConversationsClient::Options readConversationConversationsOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::conversation::ConversationsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "variables", [&] { result.variables = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::conversation
