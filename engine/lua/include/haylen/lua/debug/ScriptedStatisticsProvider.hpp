// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c5fe9dc11a1824a2ff6f55cbbed743f931a0fd83ca52c2c12fd8afce4b18bdbe`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/StatisticsClient.hpp"
#include "haylen/debug/StatisticsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Statistics` that a Lua table gives, calling the method of the table with the name of each function. The statistics of the engine, the numbers that the statistics window shows and that `debug.stats` hands scripts, such as the draw calls, the memory of the GPU and the slowest frames, which a plugin that follows the performance on the devices of the players reads when it needs them.
class ScriptedStatisticsProvider final : public haylen::debug::StatisticsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStatisticsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Statistics";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"read"});
    }

    void read(HaylenSink values) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            haylen::lua::ContractValues::pushSink(L, values, &writeDebugStatisticsValue, lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    [[nodiscard]] static haylen::debug::StatisticsClient::Value readDebugStatisticsValue(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::debug::StatisticsClient::Value result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "number", [&] { result.number = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "unit", [&] { result.unit = haylen::lua::Stack::read<haylen::debug::StatisticsClient::Unit>(L, -1); });
        return result;
    }

    static void writeDebugStatisticsValue(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::debug::StatisticsClient::Value value = readDebugStatisticsValue(L, index, storage);
        const HaylenDebugStatisticsValue converted = haylen::debug::StatisticsClient::Value::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::debug
