// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a7905aed5ac686114bf2f65a87dcfcf25139cee692d0f0b39a67b2fbb2cb7efc`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorCall3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The provider of the interface `haylen.graphics3d.BehaviorCall3D` that a Lua table gives, calling the method of the table with the name of each function. One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows, each by its place among the sockets of its kind that the operation declared. It stays valid for the call alone.
class ScriptedBehaviorCall3DProvider final : public haylen::graphics3d::BehaviorCall3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBehaviorCall3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorCall3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getInput", "setOutput", "follow", "resume", "delay", "cancelDelays", "getState", "setState", "getProperty", "setProperty", "getTime"});
    }

    [[nodiscard]] haylen::graphics3d::BehaviorCall3DClient::Value getInput(std::uint32_t input) override {
        results.clear();
        haylen::graphics3d::BehaviorCall3DClient::Value result{};
        // clang-format off
        runMethod("getInput", [&](lua_State* L) {
            haylen::lua::Stack::push(L, input);
            callMethod(L, 1, 1);
            result = readGraphics3dBehaviorCall3DValue(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void setOutput(std::uint32_t output, const haylen::graphics3d::BehaviorCall3DClient::Value& value) override {
        // clang-format off
        runMethod("setOutput", [&](lua_State* L) {
            haylen::lua::Stack::push(L, output);
            pushGraphics3dBehaviorCall3DValue(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void follow(std::uint32_t flow) override {
        // clang-format off
        runMethod("follow", [&](lua_State* L) {
            haylen::lua::Stack::push(L, flow);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resume(std::uint32_t step) override {
        // clang-format off
        runMethod("resume", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool delay(std::uint32_t flow, double seconds) override {
        bool result{};
        // clang-format off
        runMethod("delay", [&](lua_State* L) {
            haylen::lua::Stack::push(L, flow);
            haylen::lua::Stack::push(L, seconds);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancelDelays() noexcept override {
        try {
            // clang-format off
            runMethod("cancelDelays", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] std::int64_t getState(std::uint32_t index) override {
        std::int64_t result{};
        // clang-format off
        runMethod("getState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::int64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setState(std::uint32_t index, std::int64_t value) override {
        // clang-format off
        runMethod("setState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::graphics3d::BehaviorCall3DClient::Value getProperty(std::string_view pointer) override {
        results.clear();
        haylen::graphics3d::BehaviorCall3DClient::Value result{};
        // clang-format off
        runMethod("getProperty", [&](lua_State* L) {
            haylen::lua::Stack::push(L, pointer);
            callMethod(L, 1, 1);
            result = readGraphics3dBehaviorCall3DValue(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void setProperty(std::string_view pointer, const haylen::graphics3d::BehaviorCall3DClient::Value& value) override {
        // clang-format off
        runMethod("setProperty", [&](lua_State* L) {
            haylen::lua::Stack::push(L, pointer);
            pushGraphics3dBehaviorCall3DValue(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] double getTime() noexcept override {
        double result{};
        try {
            // clang-format off
            runMethod("getTime", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<double>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushF64List(lua_State* L, std::span<const double> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushGraphics3dBehaviorCall3DValue(lua_State* L, const haylen::graphics3d::BehaviorCall3DClient::Value& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        pushF64List(L, value.numbers);
        lua_setfield(L, -2, "numbers");
        haylen::lua::Stack::push(L, value.reference);
        lua_setfield(L, -2, "reference");
    }

    [[nodiscard]] static std::span<const double> readF64List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<double> items = storage.makeItems<double>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<double>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorCall3DClient::Value readGraphics3dBehaviorCall3DValue(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorCall3DClient::Value result;
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<haylen::graphics3d::BehaviorCall3DClient::ValueType>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "numbers", [&] { result.numbers = readF64List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "reference", [&] { result.reference = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::graphics3d
