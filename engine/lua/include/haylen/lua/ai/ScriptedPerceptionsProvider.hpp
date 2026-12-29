// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fdbd591f33d4890d54ca638ff6920672e69ccfc0ea356ed2f5a00f59aeea524d`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/PerceptionChange.hpp"
#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/ai/PerceptionsProvider.hpp"
#include "haylen/ai/Sense.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.Perceptions` that a Lua table gives, calling the method of the table with the name of each function. The perceptions of the agents of plugins, each kept until it is released or its owner ends. Each one remembers a record for each target that its senses perceived and forgets a target once it goes unsensed for `forgetAfter` seconds, and each update turns what happened since the update before into events in a fixed order.
class ScriptedPerceptionsProvider final : public haylen::ai::PerceptionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPerceptionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.Perceptions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "report", "update", "getRecords", "forget", "shiftOrigin"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::PerceptionsClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushAiPerceptionsOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle perception) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void report(HaylenHandle perception, const haylen::ai::PerceptionsClient::Stimulus& stimulus) override {
        // clang-format off
        runMethod("report", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            pushAiPerceptionsStimulus(L, stimulus);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void update(HaylenHandle perception, float seconds, HaylenSink events) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            haylen::lua::Stack::push(L, seconds);
            haylen::lua::ContractValues::pushSink(L, events, &writeAiPerceptionsEvent, lent);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void getRecords(HaylenHandle perception, HaylenSink records) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getRecords", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            haylen::lua::ContractValues::pushSink(L, records, &writeAiPerceptionsRecord, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool forget(HaylenHandle perception, std::uint64_t target) override {
        bool result{};
        // clang-format off
        runMethod("forget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            haylen::lua::Stack::push(L, target);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void shiftOrigin(HaylenHandle perception, haylen::math::DVec3 offset) override {
        // clang-format off
        runMethod("shiftOrigin", [&](lua_State* L) {
            haylen::lua::Stack::push(L, perception);
            haylen::lua::Stack::push(L, offset);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void pushAiPerceptionsOptions(lua_State* L, const haylen::ai::PerceptionsClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.forgetAfter);
        lua_setfield(L, -2, "forgetAfter");
        haylen::lua::Stack::push(L, value.maxRecords);
        lua_setfield(L, -2, "maxRecords");
    }

    static void pushAiPerceptionsStimulus(lua_State* L, const haylen::ai::PerceptionsClient::Stimulus& value) {
        lua_createtable(L, 0, 5);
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
    }

    [[nodiscard]] static haylen::ai::PerceptionsClient::Event readAiPerceptionsEvent(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::PerceptionsClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "change", [&] { result.change = haylen::lua::Stack::read<haylen::ai::PerceptionChange>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "record", [&] { result.record = readAiPerceptionsRecord(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ai::PerceptionsClient::Record readAiPerceptionsRecord(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::PerceptionsClient::Record result;
        haylen::lua::ContractValues::readField(L, table, "target", [&] { result.target = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sense", [&] { result.sense = haylen::lua::Stack::read<haylen::ai::Sense>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "team", [&] { result.team = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "strength", [&] { result.strength = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "time", [&] { result.time = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sensed", [&] { result.sensed = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    static void writeAiPerceptionsEvent(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::ai::PerceptionsClient::Event value = readAiPerceptionsEvent(L, index);
        const HaylenAiPerceptionsEvent converted = haylen::ai::PerceptionsClient::Event::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeAiPerceptionsRecord(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::ai::PerceptionsClient::Record value = readAiPerceptionsRecord(L, index);
        const HaylenAiPerceptionsRecord converted = haylen::ai::PerceptionsClient::Record::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::ai
