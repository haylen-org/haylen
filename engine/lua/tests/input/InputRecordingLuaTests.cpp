#include <gtest/gtest.h>

#include <lua.hpp>

#include <cstddef>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::input {

class InputRecordingLuaTest : public ::testing::Test {
  protected:
    // Loads the bytes in a new app with the identifier and the fixed rate of its manifest and returns the result or the error.
    [[nodiscard]] static std::string load(const std::string& bytes, const char* manifest) {
        test::LuaFixture fixture({{"haylen.json", manifest}});
        lua_pushlstring(fixture.lua(), bytes.data(), bytes.size());
        lua_setglobal(fixture.lua(), "bytes");
        return fixture.lua("return require('haylen.input').loadRecording(bytes).steps");
    }
};

TEST_F(InputRecordingLuaTest, RecordsAndReplaysThePlayersWithTheirRandomNumbers) {
    std::string other;
    {
        test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 30})"}});
        // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        local m = require('haylen.math')
        buttons = {'left', 'right', 'attack'}
        random = m.random(99)
        recorder = input.newRecorder({buttons = buttons, players = 2, data = random:state()})
        typed = {}
        local pattern = {2, 0, 2, 0, 0, 4, 0, 1, 1, 0}
        for step, mask in ipairs(pattern) do
            recorder:write(1, mask)
            recorder:write(2, step % 8)
            typed[#typed + 1] = mask .. ' ' .. random:integer(1, 100)
            recorder:advance(step * 7)
        end
    )");
    // clang-format on
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local recording = input.loadRecording(recorder:bytes())
        local playback = input.newPlayback(recording)
        local replayRandom = require('haylen.math').random(1)
        replayRandom:setState(playback.data)
        local same = recording.steps == 10 and recording.players == 2 and recording.buttons[3] == 'attack'
        local index = 0
        while not playback.finished do
            if index == recording.steps then error('The playback goes on past the steps of its recording.') end
            index = index + 1
            same = same and playback:mask(1) .. ' ' .. replayRandom:integer(1, 100) == typed[index] and playback:mask(2) == index % 8 and playback:hash() == index * 7
            playback:advance()
        end
        playback:seek(1)
        return tostring(same) .. ' ' .. index .. ' ' .. playback.step .. ' ' .. playback.steps
    )"), "true 10 1 10");
        // clang-format on

        EXPECT_NE(fixture.lua("input.loadRecording('nonsense')").find("The input recording is malformed: "), std::string::npos);
        EXPECT_NE(fixture.lua("recorder:write(3, 1)").find("The input recording has players from 1 to 2."), std::string::npos);
        EXPECT_NE(fixture.lua("recorder:write(1, 1 << 31)").find("The mask of a step presses a button that the input recording does not have."), std::string::npos);
        EXPECT_NE(fixture.lua("input.newRecorder({buttons = {}})").find("An input recording needs from 1 to 32 buttons."), std::string::npos);
        EXPECT_NE(fixture.lua("input.newRecorder({buttons = {'a'}, size = 1})").find("Unknown option \"size\"."), std::string::npos);
        EXPECT_NE(fixture.lua("input.newPlayback(recorder):seek(11)").find("The playback has steps from 0 to 10."), std::string::npos);
        EXPECT_NE(fixture.lua("random:setState('short')").find("A random state needs 32 bytes."), std::string::npos);
        EXPECT_NE(fixture.lua("random:setState(string.rep('\\0', 32))").find("A random state cannot be all zeros."), std::string::npos);

        fixture.runLua("saved = recorder:bytes()");
        lua_getglobal(fixture.lua(), "saved");
        std::size_t size = 0;
        const char* data = lua_tolstring(fixture.lua(), -1, &size);
        other.assign(data, size);
        lua_pop(fixture.lua(), 1);
    }
    EXPECT_EQ(load(other, R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 30})"), "10");
    EXPECT_NE(load(other, R"({"name": "Other", "identifier": "com.haylen.app.other", "fixedRate": 30})").find("The recording belongs to another app."), std::string::npos);
    EXPECT_NE(load(other, R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 60})").find("The recording was made at 30"), std::string::npos);
}

// A recording plays into an action map whose sequence turns the facing of the fighter around, so a run follows the forward button that the facing names.
TEST_F(InputRecordingLuaTest, ReplaysSequencesThroughAnActionMap) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 30})"}});
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        local scene = require('haylen.scene')
        local recorder = input.newRecorder({buttons = {'left', 'right'}})
        for _, mask in ipairs({2, 0, 2, 0, 0, 1, 0, 1}) do
            recorder:write(1, mask)
            recorder:advance()
        end
        playback = input.newPlayback(input.loadRecording(recorder:bytes()))
        fighter = input.newActionMap({keyboard = false, mouse = false, gamepad = false, virtual = false, actions = {
            actions = {
                {name = 'left', type = 'button'},
                {name = 'right', type = 'button'},
                {name = 'run', type = 'button', trigger = {type = 'sequence', actions = {'right', 'right'}, seconds = 0.1}},
            },
            directions = {back = 'left', forward = 'right'},
        }})
        runs = {}
        scene.push({fixedUpdate = function()
            if playback.finished then return end
            if fighter:stepPressed('run') then runs[#runs + 1] = playback.step end
            fighter.facing = playback.step >= 4 and -1 or 1
            playback:advance()
        end})
        fighter:play(playback)
    )");
    // clang-format on
    fixture.frames(1, 0.0);
    fixture.frames(12, 1.0 / 30.0);
    EXPECT_EQ(fixture.lua("return table.concat(runs, ' ') .. ' ' .. fighter.facing .. ' ' .. fighter.directions.forward"), "2 7 -1 right");

    EXPECT_EQ(fixture.lua("fighter.frozen = true fighter.directions = nil fighter:stop() return tostring(fighter.frozen) .. ' ' .. tostring(fighter.directions)"), "true nil");
    EXPECT_NE(fixture.lua("fighter:play(playback, {player = 2})").find("The input recording has no player 2."), std::string::npos);
    EXPECT_NE(fixture.lua("fighter:play(playback, {seat = 1})").find("Unknown option \"seat\"."), std::string::npos);
    EXPECT_NE(fixture.lua("fighter.directions = {back = 'left'}").find("The directions of the action map name two different actions, the back and the forward one."), std::string::npos);
}

} // namespace haylen::lua::input
