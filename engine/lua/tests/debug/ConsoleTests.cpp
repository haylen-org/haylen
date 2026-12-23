#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "haylen/core/FrameClock.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "support/ConsoleRequests.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::debug {

TEST(ConsoleTest, RunsTheCommandsOfLuaUntilTheirOwnerEnds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        gold = 0
        owner = {}
        debugging.addCommand('gold', function(amount, reason)
            gold = gold + amount
            return 'Gold ' .. gold .. (reason and ' for ' .. reason or '')
        end, {help = 'Adds gold.', args = {'integer', 'string?'}, owner = owner})
        debugging.addCommand('crash', function() error('The shop is closed.') end)
        debugging.addCommand('table', function() return {} end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('gold 50 quest') return tostring(ok) .. ' ' .. output"), "true Gold 50 for quest");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('gold x') return tostring(ok) .. ' ' .. output"), "false The command \"gold\" needs an integer as its first argument, not \"x\". Type it as \"gold <integer> [word]\".");
    EXPECT_NE(fixture.lua("local ok, output = debugging.runCommand('crash') return output").find("The shop is closed."), std::string::npos);
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('table') return output"), "A console command returns a string, a number or nothing.");
    EXPECT_EQ(fixture.lua("for _, command in ipairs(debugging.commands()) do if command.name == 'gold' then return command.usage .. ' ' .. command.help end end"), "gold <integer> [word] Adds gold.");
    EXPECT_NE(fixture.lua("debugging.addCommand('x', print, {args = {'colour'}})").find("The argument kind \"colour\" is unknown."), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.addCommand('x', print, {sound = true})").find("Unknown option \"sound\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(debugging.removeCommand('table')) .. ' ' .. tostring(debugging.removeCommand('table'))"), "true false");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('table') return output"), "There is no command \"table\". Type \"help\" to list the commands.");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('gold 1') return output"), "There is no command \"gold\". Type \"help\" to list the commands.");
}

TEST(ConsoleTest, RunsLinesFromOutsideOnlyInDevelopmentOrWhenTheAppTurnsItOn) {
    {
        test::LuaFixture fixture;
        haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
        EXPECT_FALSE(plugin.isConsoleEnabled());
        EXPECT_FALSE(plugin.getConsole().hasCommand("lua"));

        std::string answer;
        haylen::core::Json commands;
        test::ConsoleRequests requests;
        requests.submit("help", [&answer](const haylen::debug::Console::Result& result) { answer = result.output; });
        requests.requestCommands([&commands](const haylen::core::Json& list) { commands = list; });
        fixture.frames(1);
        EXPECT_EQ(answer, "The console is off outside development runs. Set \"debug.console\" to true in \"haylen.json\" to turn it on.");
        EXPECT_EQ(commands, haylen::core::Json::array());
        EXPECT_EQ(fixture.lua("local ok, output = require('haylen.debug').runCommand('timeScale 0.5') return output"), "The time scale is 0.5.");
        EXPECT_EQ(fixture.lua("local debugging = require('haylen.debug') return tostring(debugging.consoleEnabled()) .. ' ' .. tostring(debugging.inspectorVisible())"), "false false");
        EXPECT_NE(fixture.lua("require('haylen.debug').setInspectorVisible(true)").find("The inspector is off outside development runs."), std::string::npos);
        EXPECT_DOUBLE_EQ(fixture.engine().getClock().getTimeScale(), 0.5);
    }

    {
        test::LuaFixture fixture({{"haylen.json", R"({"name": "Console", "identifier": "com.haylen.app.console", "debug": {"console": true}})"}});
        std::string answer;
        haylen::core::Json commands;
        test::ConsoleRequests requests;
        requests.submit("pause true", [&answer](const haylen::debug::Console::Result& result) { answer = result.output; });
        requests.requestCommands([&commands](const haylen::core::Json& list) { commands = list; });
        fixture.frames(1);
        EXPECT_EQ(answer, "The app is paused.");
        EXPECT_TRUE(fixture.engine().isPaused());
        EXPECT_EQ(fixture.lua("local debugging = require('haylen.debug') debugging.setInspectorVisible(true) local shown = debugging.inspectorVisible() debugging.setInspectorVisible(false) return tostring(debugging.consoleEnabled()) .. ' ' .. tostring(shown) .. ' ' .. tostring(debugging.inspectorVisible())"), "true true false");

        const auto draw = std::ranges::find(commands, "draw", [](const haylen::core::Json& command) { return command.at("name").get<std::string>(); });
        ASSERT_NE(draw, commands.end());
        EXPECT_EQ(draw->at("usage"), "draw [word] [boolean]");
        EXPECT_EQ(draw->at("arguments"), (haylen::core::Json{"string?", "boolean?"}));
    }
}

TEST(ConsoleTest, CyclesTheStatisticsAndSwitchesEveryDrawingWithoutArguments) {
    test::LuaFixture fixture({}, nullptr, {.development = true});
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    fixture.runLua("player = {speed = 220} debugging = require('haylen.debug')");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('lua player.speed * 2') return output"), "440");
    EXPECT_EQ(fixture.lua("debugging.runCommand('lua player.speed = 300') return player.speed"), "300");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('lua (') return tostring(ok)"), "false");

    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('stats') return output"), "The statistics are \"compact\".");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('stats') return output"), "The statistics are \"full\".");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('stats') return output"), "The statistics are \"off\".");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('draw physics2d') return output"), "The drawing \"physics2d\" is on.");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('draw floor') return tostring(ok) .. ' ' .. output"), "false There is no drawing \"floor\". The drawings are \"bounds2d\", \"lights3d\", \"navigation2d\", \"navigation3d\", \"physics2d\", \"physics3d\" and \"shadows3d\".");
    EXPECT_FALSE(plugin.isDrawing("floor"));
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('draw') return output"), "The drawings are off.");
    EXPECT_EQ(fixture.lua("local ok, output = debugging.runCommand('draw') return output"), "The drawings are on.");
    EXPECT_TRUE(plugin.isDrawing("bounds2d"));
}

TEST(ConsoleTest, NamesTheArgumentsThatAreNotAList) {
    test::LuaFixture fixture;
    EXPECT_NE(fixture.lua("require('haylen.debug').addCommand('gold', function() end, {args = 1})").find("The option \"args\" of \"addCommand\" is invalid: table expected, got number."), std::string::npos);
}

} // namespace haylen::lua::debug
