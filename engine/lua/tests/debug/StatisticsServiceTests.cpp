#include <gtest/gtest.h>

#include <set>
#include <sstream>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/StatisticsClient.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::debug {

// The service of the statistics and `debug.stats` tell the same numbers under the same names.
class StatisticsServiceTest : public ::testing::Test {
  protected:
    static void addName(void* user, const void* item) {
        static_cast<std::set<std::string>*>(user)->emplace(haylen::core::ContractStruct::read<haylen::debug::StatisticsClient::Value>(item).name);
    }

    test::LuaFixture fixture;
};

// The service leaves the kind of a counted type out, which is no number, and the seconds of an event loop that waits for work from outside.
TEST_F(StatisticsServiceTest, NamesTheNumbersAsScriptsReadThem) {
    fixture.frames(3);
    // clang-format off
    fixture.runLua(R"(
        names = {}
        local Walk = {}
        function Walk.collect(value, path)
            if type(value) == 'table' then
                for key, item in pairs(value) do Walk.collect(item, path and path .. '.' .. key or key) end
            elseif type(value) == 'boolean' or type(value) == 'number' and not (path == 'eventLoop.idle' and value < 0) then
                names[#names + 1] = path
            end
        end
        Walk.collect(require('haylen.debug').stats())
    )");
    // clang-format on
    std::set<std::string> expected;
    std::istringstream lines(fixture.lua("return table.concat(names, '\\n')"));
    for (std::string line; std::getline(lines, line);) {
        expected.insert(line);
    }

    std::set<std::string> told;
    fixture.engine().getClient<haylen::debug::StatisticsClient>().read(HaylenSink{.write = &addName, .user = &told});
    EXPECT_EQ(told, expected);
}

} // namespace haylen::lua::debug
