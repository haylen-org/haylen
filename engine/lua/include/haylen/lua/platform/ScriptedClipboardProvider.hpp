// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ca131587efdc3992f43613507d1bf846297acef0286046aee296c822d2c41cfc`.
#pragma once

#include <array>
#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/platform/ClipboardClient.hpp"
#include "haylen/platform/ClipboardProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Clipboard` that a Lua table gives, calling the method of the table with the name of each function. The clipboard of the system, which the app writes text to and reads text from. The runtime of a platform provides it where the platform has a clipboard that apps reach.
class ScriptedClipboardProvider final : public haylen::platform::ClipboardProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedClipboardProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Clipboard";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"setText", "getText", "readText"});
    }

    void setText(std::string_view text, HaylenCallback answer) override {
        // clang-format off
        runMethod("setText", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
            callCompleting(L, "setText", 2, kPlatformAnswerFailure);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view getText() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getText", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void readText(HaylenCallback contents) override {
        // clang-format off
        runMethod("readText", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, contents, &callPlatformClipboardContents);
            callCompleting(L, "readText", 1, kPlatformClipboardContentsFailure);
        });
        // clang-format on
    }

  private:
    static constexpr std::array<std::string_view, 2> kPlatformAnswerFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kPlatformAnswerFailure{.holder = nullptr, .state = "state", .states = kPlatformAnswerFailureStates, .code = nullptr, .message = "message", .data = "missing"};

    static constexpr std::array<std::string_view, 2> kPlatformClipboardContentsFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kPlatformClipboardContentsFailure{.holder = "answer", .state = "state", .states = kPlatformClipboardContentsFailureStates, .code = nullptr, .message = "message", .data = "missing"};

    static void callPlatformAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::Answer value = readPlatformAnswer(L, index, storage);
        const HaylenPlatformAnswer converted = haylen::platform::Answer::toC(value);
        callback.invoke(converted.header);
    }

    static void callPlatformClipboardContents(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::ClipboardClient::Contents value = readPlatformClipboardContents(L, index, storage);
        const HaylenPlatformClipboardContents converted = haylen::platform::ClipboardClient::Contents::toC(value);
        callback.invoke(converted.header);
    }

    [[nodiscard]] static haylen::platform::Answer readPlatformAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Answer result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::AnswerState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "missing", [&] { result.missing = readPlatformAnswerRequirementList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::platform::AnswerRequirement readPlatformAnswerRequirement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AnswerRequirement result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "file", [&] { result.file = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "snippet", [&] { result.snippet = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformAnswerRequirement> readPlatformAnswerRequirementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAnswerRequirement> items = storage.makeItems<HaylenPlatformAnswerRequirement>(count);
        const std::span<haylen::platform::AnswerRequirement> values = storage.makeItems<haylen::platform::AnswerRequirement>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformAnswerRequirement(L, -1, storage); });
            items[position] = haylen::platform::AnswerRequirement::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::ClipboardClient::Contents readPlatformClipboardContents(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::ClipboardClient::Contents result;
        haylen::lua::ContractValues::readField(L, table, "answer", [&] { result.answer = readPlatformAnswer(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
