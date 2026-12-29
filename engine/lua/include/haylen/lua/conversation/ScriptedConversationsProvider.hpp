// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d9ed7a948279276e7eb35ff9d9a83c9f70ccfe37e3c9b4894643d0089248d5af`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/conversation/ConversationsClient.hpp"
#include "haylen/conversation/ConversationsProvider.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The provider of the service `haylen.conversation.Conversations` that a Lua table gives, calling the method of the table with the name of each function. The walks through conversations, each one read from the text of a `.conversation` document and ended by `release` or the end of its owner.
class ScriptedConversationsProvider final : public haylen::conversation::ConversationsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConversationsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.conversation.Conversations";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "restore", "release", "getLine", "getChoices", "isFinished", "getNodeName", "getVisits", "advance", "choose", "refreshChoices", "getVariable", "setVariable", "takeCommands", "save"});
    }

    [[nodiscard]] HaylenHandle create(std::string_view document, std::string_view node, HaylenOwner owner, const haylen::conversation::ConversationsClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::Stack::push(L, document);
            haylen::lua::Stack::push(L, node);
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushConversationConversationsOptions(L, options);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle restore(std::string_view document, std::string_view saved, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("restore", [&](lua_State* L) {
            haylen::lua::Stack::push(L, document);
            haylen::lua::Stack::push(L, saved);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle walk) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::conversation::ConversationsClient::Line getLine(HaylenHandle walk) override {
        results.clear();
        haylen::conversation::ConversationsClient::Line result{};
        // clang-format off
        runMethod("getLine", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 1);
            result = readConversationConversationsLine(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void getChoices(HaylenHandle walk, HaylenSink choices) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getChoices", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::ContractValues::pushSink(L, choices, &writeConversationConversationsChoice, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isFinished(HaylenHandle walk) override {
        bool result{};
        // clang-format off
        runMethod("isFinished", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getNodeName(HaylenHandle walk) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getNodeName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::int64_t getVisits(HaylenHandle walk, std::string_view node) override {
        std::int64_t result{};
        // clang-format off
        runMethod("getVisits", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::Stack::push(L, node);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::int64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void advance(HaylenHandle walk) override {
        // clang-format off
        runMethod("advance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void choose(HaylenHandle walk, std::uint32_t place) override {
        // clang-format off
        runMethod("choose", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::Stack::push(L, place);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool refreshChoices(HaylenHandle walk) override {
        bool result{};
        // clang-format off
        runMethod("refreshChoices", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] const haylen::core::Variant& getVariable(HaylenHandle walk, std::string_view name) override {
        // clang-format off
        runMethod("getVariable", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 1);
            getVariableResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getVariableResult;
    }

    void setVariable(HaylenHandle walk, std::string_view name, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("setVariable", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::Stack::push(L, name);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void takeCommands(HaylenHandle walk, HaylenSink commands) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("takeCommands", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            haylen::lua::ContractValues::pushSink(L, commands, &writeConversationConversationsCommand, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view save(HaylenHandle walk) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            haylen::lua::Stack::push(L, walk);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    static void pushConversationConversationsOptions(lua_State* L, const haylen::conversation::ConversationsClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::VariantConverter::push(L, value.variables);
        lua_setfield(L, -2, "variables");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    [[nodiscard]] static haylen::conversation::ConversationsClient::Choice readConversationConversationsChoice(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::conversation::ConversationsClient::Choice result;
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::conversation::ConversationsClient::Command readConversationConversationsCommand(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::conversation::ConversationsClient::Command result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "arguments", [&] { result.arguments = haylen::lua::VariantConverter::read(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::conversation::ConversationsClient::Line readConversationConversationsLine(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::conversation::ConversationsClient::Line result;
        haylen::lua::ContractValues::readField(L, table, "speaker", [&] { result.speaker = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "tags", [&] { result.tags = readStringList(L, -1, storage); });
        return result;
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

    static void writeConversationConversationsChoice(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::conversation::ConversationsClient::Choice value = readConversationConversationsChoice(L, index, storage);
        const HaylenConversationConversationsChoice converted = haylen::conversation::ConversationsClient::Choice::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeConversationConversationsCommand(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::conversation::ConversationsClient::Command value = readConversationConversationsCommand(L, index, storage);
        const HaylenConversationConversationsCommand converted = haylen::conversation::ConversationsClient::Command::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::core::Variant getVariableResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::conversation
