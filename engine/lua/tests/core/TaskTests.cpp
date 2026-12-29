#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(TaskTest, RunsATaskUntilItFinishesAndSettlesItsPromise) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        task = haylen.spawn(function()
            async.sleep(10):await()
            finished = true
            return 'loaded', 'more'
        end)
        silent = haylen.spawn(function() end)
        nested = haylen.spawn(function() return haylen.spawn(function() async.sleep(10):await() return 7 end).promise end)
        async.spawn(function() settled = tostring(task.promise:await()) end)
        async.spawn(function() quiet = tostring(silent.promise:await()) end)
        async.spawn(function() inner = tostring(nested.promise:await()) end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(task.active)"), "true");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return settled ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(finished) .. ' ' .. settled .. ' ' .. tostring(task.active)"), "true loaded false");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return quiet ~= nil and inner ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return quiet .. ' ' .. inner"), "nil 7");
    EXPECT_NE(fixture.lua("haylen.spawn(1)").find("function expected"), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.spawn(function() end, {priority = 1})").find("Unknown option \"priority\"."), std::string::npos);
}

// A task ends with its owner or its own cancellation, and its promise rejects with the code `cancelled` without stopping the app.
TEST(TaskTest, CancelsATaskWithItsOwnerOrItsCancel) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        owned = {}
        waiting = haylen.spawn(function() async.sleep(60000):await() reached = true end, {owner = owned})
        stopped = haylen.spawn(function() async.sleep(60000):await() reached = true end)
        async.spawn(function()
            local _, message, failure = stopped.promise:await()
            summary = message .. ' ' .. failure.code
        end)
    )");
    // clang-format on
    fixture.runLua("stopped:cancel() owned = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "The task was cancelled. cancelled");
    EXPECT_EQ(fixture.lua("return tostring(waiting.active) .. ' ' .. tostring(stopped.active) .. ' ' .. tostring(reached)"), "false false nil");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A task that raises a cancellation, such as the failure of a call that was given up, stops as cancelled, while every other error reaches the error screen.
TEST(TaskTest, StopsATaskThatRaisesACancellationWithoutTheErrorScreen) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        cancellation = haylen.newCancellation()
        task = haylen.spawn(function()
            local promise = require('haylen.bridge').callAsync('store.buy', nil, {cancel = cancellation})
            local answer, _, failure = promise:await()
            if not answer then
                error(failure)
            end
        end)
        async.spawn(function() error({code = 'cancelled', message = 'The purchase was given up.'}) end)
        cancellation:cancel()
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(task.active) .. ' ' .. tostring(task.promise:isDone())"), "false true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("async.spawn(function() error({code = 'declined', message = 'The purchase failed.'}) end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
}

TEST(TaskTest, ReportsTheErrorOfATaskAndRejectsItsPromise) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        task = haylen.spawn(function() error('The task broke.', 0) end)
        async.spawn(function()
            local value, message = task.promise:await()
            settled = tostring(value) .. ' ' .. tostring(message)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("The task broke."), std::string::npos);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return settled ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(task.active) .. ' ' .. settled"), "false nil The task broke.");
}

} // namespace haylen::lua::core
