#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Module.hpp"

namespace haylen::bench {

// The Lua module `benchmark` of the benchmark packages, which prints their rows through `BenchmarkTable`, so a benchmark written in Lua shows the same percentiles and joins the same file of results as the benchmarks of C++. The function `benchmark.titles(subject, columns)` starts a table with the titles of the columns that its rows add, and `benchmark.row(name, milliseconds, values)` adds the row of the milliseconds of each run with one value for each of those columns.
class BenchmarkModule final : public lua::Module {
  public:
    static constexpr std::string_view kName = "benchmark";

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] std::string_view getPlugin() const noexcept override;
    void install(core::Engine& engine, lua_State* L) override;

  private:
    static int open(lua_State* L);
    static int printTitles(lua_State* L);
    static int addRow(lua_State* L);

    std::vector<std::string> columns;
};

} // namespace haylen::bench
