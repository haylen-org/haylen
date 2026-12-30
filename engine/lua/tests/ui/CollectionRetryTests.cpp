#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

// A collection in an app that leaves the timers of the engine out.
class CollectionRetryTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.timers"]}})"}}};
};

// The pause after a failed page follows the time of the frames, so the page loads again in an app without timers.
TEST_F(CollectionRetryTest, LoadsAPageAgainInAnAppWithoutTimers) {
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        local ui = require('haylen.ui')
        loads, failures = 0, 0
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, placeholder = 'wait', onFail = function() failures = failures + 1 end, types = {
            entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}},
            wait = {template = ui.label{text = 'Loading', height = 60}},
        }}})
        gui:collection('pages'):setPages({count = 10, pageSize = 10, load = function(first, count)
            loads = loads + 1
            local failed = loads == 1
            return async.promise(function()
                if failed then error({code = 'timeout', message = 'The server did not answer.'}, 0) end
                local page = {}
                for index = 1, count do page[index] = {id = 'e' .. index, type = 'entry', title = 'Entry ' .. index} end
                return page
            end)
        end})
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return failures") == "1"; }));
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return loads"), "1");
    fixture.frames(10, 0.1);
    EXPECT_EQ(fixture.lua("return loads .. ' ' .. failures"), "2 1");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::ui
