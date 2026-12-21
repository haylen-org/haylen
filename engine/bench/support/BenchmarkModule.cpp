#include "support/BenchmarkModule.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

std::string_view BenchmarkModule::getName() const noexcept {
    return kName;
}

std::string_view BenchmarkModule::getPlugin() const noexcept {
    return "haylen.lua";
}

void BenchmarkModule::install(core::Engine&, lua_State* L) {
    lua::Binding::preload(L, kName.data(), &BenchmarkModule::open);
}

int BenchmarkModule::open(lua_State* L) {
    const luaL_Reg functions[] = {{"titles", &lua::Binding::native<&BenchmarkModule::printTitles>}, {"row", &lua::Binding::native<&BenchmarkModule::addRow>}, {nullptr, nullptr}};
    lua::Binding::newModule(L, functions);
    return 1;
}

int BenchmarkModule::printTitles(lua_State* L) {
    const auto subject = lua::Stack::read<std::string>(L, 1);
    BenchmarkModule& module = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<BenchmarkModule>();
    module.columns = lua::Stack::read<std::optional<std::vector<std::string>>>(L, 2).value_or(std::vector<std::string>{});

    std::vector<std::string_view> titles(module.columns.begin(), module.columns.end());
    BenchmarkTable::printTitles(subject, titles);
    return 0;
}

int BenchmarkModule::addRow(lua_State* L) {
    const auto name = lua::Stack::read<std::string>(L, 1);
    const auto milliseconds = lua::Stack::read<std::vector<double>>(L, 2);
    const auto values = lua::Stack::read<std::optional<std::vector<std::string>>>(L, 3).value_or(std::vector<std::string>{});
    const BenchmarkModule& module = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<BenchmarkModule>();
    if (values.size() != module.columns.size()) {
        throw std::invalid_argument(std::format("The row \"{}\" gives {} values, but its table has {} columns. Give one value for each title of \"benchmark.titles\".", name, values.size(), module.columns.size()));
    }

    std::vector<BenchmarkTable::Column> columns;
    columns.reserve(values.size());
    for (std::size_t index = 0; index < values.size(); ++index) {
        columns.push_back({module.columns[index], values[index]});
    }

    BenchmarkTable::addRow(name, milliseconds, columns);
    return 0;
}

} // namespace haylen::bench
