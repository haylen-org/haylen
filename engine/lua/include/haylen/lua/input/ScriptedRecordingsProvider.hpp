// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a4ea4da75648d78ccde6b7718caee1bbc0fdd94b7790005b6eae13360dd2925d`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecordingsClient.hpp"
#include "haylen/input/RecordingsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Recordings` that a Lua table gives, calling the method of the table with the name of each function. The input of a run on every fixed step, which plugins record and bring back, such as the replays of a match: one number for each player on each step, whose bit `n` is the button `n` of the recording, with data of the app and an optional hash of its state on each step that tells where a replay goes another way. The function `readStepButtons` of `haylen.input.ActionMaps` reads such a number from a map, and `haylen.input.Playbacks` hands the steps back.
class ScriptedRecordingsProvider final : public haylen::input::RecordingsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRecordingsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Recordings";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "decode", "release", "describe", "getButtons", "write", "advance", "encode"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::input::RecordingsClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushInputRecordingsOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle decode(std::span<const std::byte> bytes, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("decode", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, bytes);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle recording) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::input::RecordingsClient::Description describe(HaylenHandle recording) override {
        results.clear();
        haylen::input::RecordingsClient::Description result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            callMethod(L, 1, 1);
            result = readInputRecordingsDescription(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void getButtons(HaylenHandle recording, HaylenSink buttons) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getButtons", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            haylen::lua::ContractValues::pushSink(L, buttons, &writeInputRecordingsButton, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            haylen::lua::Stack::push(L, player);
            haylen::lua::Stack::push(L, buttons);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void advance(HaylenHandle recording, const haylen::input::RecordingsClient::Step& step) override {
        // clang-format off
        runMethod("advance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            pushInputRecordingsStep(L, step);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::span<const std::byte> encode(HaylenHandle recording) override {
        results.clear();
        std::span<const std::byte> result{};
        // clang-format off
        runMethod("encode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readBytes(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushInputRecordingsOptions(lua_State* L, const haylen::input::RecordingsClient::Options& value) {
        lua_createtable(L, 0, 3);
        pushStringList(L, value.buttons);
        lua_setfield(L, -2, "buttons");
        haylen::lua::Stack::push(L, value.players);
        lua_setfield(L, -2, "players");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
    }

    static void pushInputRecordingsStep(lua_State* L, const haylen::input::RecordingsClient::Step& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.hashed);
        lua_setfield(L, -2, "hashed");
        haylen::lua::Stack::push(L, value.hash);
        lua_setfield(L, -2, "hash");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::input::RecordingsClient::Button readInputRecordingsButton(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecordingsClient::Button result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::input::RecordingsClient::Description readInputRecordingsDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecordingsClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "players", [&] { result.players = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "buttons", [&] { result.buttons = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "steps", [&] { result.steps = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    static void writeInputRecordingsButton(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::RecordingsClient::Button value = readInputRecordingsButton(L, index, storage);
        const HaylenInputRecordingsButton converted = haylen::input::RecordingsClient::Button::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::input
