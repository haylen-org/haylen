// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c96632111227ef0f382c3fadc3515963da0d570af6533e7c210b11e74f6bcd05`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/ai/Sense.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.Perceptions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The perceptions of the agents of plugins, each kept until it is released or its owner ends. Each one remembers a record for each target that its senses perceived and forgets a target once it goes unsensed for `forgetAfter` seconds, and each update turns what happened since the update before into events in a fixed order.
class PerceptionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.Perceptions";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"create", &create},
            {"release", &release},
            {"report", &report},
            {"update", &update},
            {"getRecords", &getRecords},
            {"forget", &forget},
            {"shiftOrigin", &shiftOrigin},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readAiPerceptionsOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(perception);
            return 0;
        });
        // clang-format on
    }

    static int report(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto stimulus = readAiPerceptionsStimulus(L, 3);
            client.report(perception, stimulus);
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto seconds = haylen::lua::Stack::read<float>(L, 3);
            const auto events = haylen::lua::ContractValues::readSink(L, 4, &pushCAiPerceptionsEvent, storage);
            client.update(perception, seconds, events);
            return 0;
        });
        // clang-format on
    }

    static int getRecords(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto records = haylen::lua::ContractValues::readSink(L, 3, &pushCAiPerceptionsRecord, storage);
            client.getRecords(perception, records);
            return 0;
        });
        // clang-format on
    }

    static int forget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto target = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto result = client.forget(perception, target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int shiftOrigin(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::PerceptionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto perception = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto offset = haylen::lua::Stack::read<haylen::math::DVec3>(L, 3);
            client.shiftOrigin(perception, offset);
            return 0;
        });
        // clang-format on
    }

    static void pushAiPerceptionsEvent(lua_State* L, const haylen::ai::PerceptionsClient::Event& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.change);
        lua_setfield(L, -2, "change");
        pushAiPerceptionsRecord(L, value.record);
        lua_setfield(L, -2, "record");
    }

    static void pushAiPerceptionsRecord(lua_State* L, const haylen::ai::PerceptionsClient::Record& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.target);
        lua_setfield(L, -2, "target");
        haylen::lua::Stack::push(L, value.sense);
        lua_setfield(L, -2, "sense");
        haylen::lua::Stack::push(L, value.team);
        lua_setfield(L, -2, "team");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.strength);
        lua_setfield(L, -2, "strength");
        haylen::lua::Stack::push(L, value.time);
        lua_setfield(L, -2, "time");
        haylen::lua::Stack::push(L, value.sensed);
        lua_setfield(L, -2, "sensed");
    }

    static void pushCAiPerceptionsEvent(lua_State* L, const void* value) {
        pushAiPerceptionsEvent(L, haylen::core::ContractStruct::read<haylen::ai::PerceptionsClient::Event>(value));
    }

    static void pushCAiPerceptionsRecord(lua_State* L, const void* value) {
        pushAiPerceptionsRecord(L, haylen::core::ContractStruct::read<haylen::ai::PerceptionsClient::Record>(value));
    }

    [[nodiscard]] static haylen::ai::PerceptionsClient::Options readAiPerceptionsOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::PerceptionsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "forgetAfter", [&] { result.forgetAfter = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxRecords", [&] { result.maxRecords = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ai::PerceptionsClient::Stimulus readAiPerceptionsStimulus(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::PerceptionsClient::Stimulus result;
        haylen::lua::ContractValues::readField(L, table, "target", [&] { result.target = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sense", [&] { result.sense = haylen::lua::Stack::read<haylen::ai::Sense>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "team", [&] { result.team = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "strength", [&] { result.strength = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
