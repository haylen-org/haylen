// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b25e598e8b1cd20341f6752967543a7ecfa264194e939832ed1d4d9955a964b9`.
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
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/SystemDisplaysProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.SystemDisplays` that a Lua table gives, calling the method of the table with the name of each function. The displays of the device and where the window of the app shows among them, which the runtime of every platform provides, since every platform has at least the display that shows the app. The engine lists them with the displays that plugins add through `haylen.platform.Displays`.
class ScriptedSystemDisplaysProvider final : public haylen::platform::SystemDisplaysProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSystemDisplaysProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.SystemDisplays";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getDisplays", "getWindowDisplayId", "hasUnlistedDisplays", "requestEveryScreen", "getWindowFrame"});
    }

    [[nodiscard]] haylen::platform::SystemDisplaysClient::List getDisplays() override {
        results.clear();
        haylen::platform::SystemDisplaysClient::List result{};
        // clang-format off
        runMethod("getDisplays", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readPlatformSystemDisplaysList(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getWindowDisplayId() override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getWindowDisplayId", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool hasUnlistedDisplays() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("hasUnlistedDisplays", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void requestEveryScreen(HaylenCallback answer) override {
        // clang-format off
        runMethod("requestEveryScreen", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
            callCompleting(L, "requestEveryScreen", 1, kPlatformAnswerFailure);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::math::Rect2D getWindowFrame() override {
        haylen::math::Rect2D result{};
        // clang-format off
        runMethod("getWindowFrame", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static constexpr std::array<std::string_view, 2> kPlatformAnswerFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kPlatformAnswerFailure{.holder = nullptr, .state = "state", .states = kPlatformAnswerFailureStates, .code = nullptr, .message = "message", .data = "missing"};

    static void callPlatformAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::Answer value = readPlatformAnswer(L, index, storage);
        const HaylenPlatformAnswer converted = haylen::platform::Answer::toC(value);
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

    [[nodiscard]] static haylen::platform::SystemDisplaysClient::Display readPlatformSystemDisplaysDisplay(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemDisplaysClient::Display result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "bounds", [&] { result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "workArea", [&] { result.workArea = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshRate", [&] { result.refreshRate = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "headroom", [&] { result.headroom = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "primary", [&] { result.primary = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modes", [&] { result.modes = readPlatformSystemDisplaysModeList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformSystemDisplaysDisplay> readPlatformSystemDisplaysDisplayList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformSystemDisplaysDisplay> items = storage.makeItems<HaylenPlatformSystemDisplaysDisplay>(count);
        const std::span<haylen::platform::SystemDisplaysClient::Display> values = storage.makeItems<haylen::platform::SystemDisplaysClient::Display>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformSystemDisplaysDisplay(L, -1, storage); });
            items[position] = haylen::platform::SystemDisplaysClient::Display::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::SystemDisplaysClient::List readPlatformSystemDisplaysList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemDisplaysClient::List result;
        haylen::lua::ContractValues::readField(L, table, "displays", [&] { result.displays = readPlatformSystemDisplaysDisplayList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::platform::SystemDisplaysClient::Mode readPlatformSystemDisplaysMode(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemDisplaysClient::Mode result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshRate", [&] { result.refreshRate = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformSystemDisplaysMode> readPlatformSystemDisplaysModeList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformSystemDisplaysMode> items = storage.makeItems<HaylenPlatformSystemDisplaysMode>(count);
        const std::span<haylen::platform::SystemDisplaysClient::Mode> values = storage.makeItems<haylen::platform::SystemDisplaysClient::Mode>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformSystemDisplaysMode(L, -1); });
            items[position] = haylen::platform::SystemDisplaysClient::Mode::toC(values[position]);
        }
        return items;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
