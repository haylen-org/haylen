#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::conversation {

TEST(ConversationTest, LoadsAssetsLocalizesLinesAndEndsListenersWithTheirOwner) {
    // clang-format off
    test::LuaFixture fixture({{"content/talk/smith.conversation", R"({
        "variables": {"gold": 30},
        "nodes": {
            "start": {
                "steps": [{"speaker": "smith", "text": "smith.hello"}, {"command": "shake"}, {"text": "Plain text."}],
                "choices": [{"text": "choice.buy", "if": "gold >= 10", "next": "start"}, {"text": "choice.leave"}]
            }
        }
    })"}});
    fixture.runLua(R"(
        local assets = require('haylen.assets')
        conversation = require('haylen.conversation')
        require('haylen.localization').addTexts('en', {smith = {hello = 'Welcome, you have {gold} coins.'}, choice = {buy = 'Buy', leave = 'Leave'}})
        require('haylen.localization').setLanguage('en')
        talk = assets.load('talk/smith.conversation')
        state = talk:start('start', {variables = {gold = 12}, seed = 5})
        owner = {}
        heard = {}
        state:on('command', function(name) heard[#heard + 1] = name end, {owner = owner})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return state.line.text .. ' | ' .. state.line.key .. ' | ' .. state.line.speaker"), "Welcome, you have 12 coins. | smith.hello | smith");
    EXPECT_EQ(fixture.lua("state:advance() return state.line.text .. ' ' .. #heard .. ' ' .. heard[1]"), "Plain text. 1 shake");
    EXPECT_EQ(fixture.lua("state:advance() local list = state.choices return #list .. ' ' .. list[1].text .. ' ' .. list[2].key"), "2 Buy choice.leave");
    EXPECT_EQ(fixture.lua("saved = state:save() local copy = talk:restore(saved) return #copy.choices .. ' ' .. copy.node .. ' ' .. copy:visits('start')"), "2 start 1");
    fixture.runLua("owner = nil collectgarbage() collectgarbage() state:choose(1) state:advance()");
    EXPECT_EQ(fixture.lua("return #heard"), "1");
    EXPECT_EQ(fixture.lua("state:advance() state:choose(2) return tostring(state.finished) .. ' ' .. tostring(state.line)"), "true nil");
    EXPECT_NE(fixture.lua("state:on('ended', print)").find("The conversation has no event \"ended\". Its only event is \"command\"."), std::string::npos);
    EXPECT_NE(fixture.lua("talk:start('start', {speed = 1})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(fixture.lua("conversation.newConversation({nodes = {a = {next = 'b'}}})").find("The key \"nodes.a.next\" of the table of \"conversation.newConversation\" leads to the node \"b\", which the conversation does not have."), std::string::npos);
    EXPECT_EQ(fixture.lua("return table.concat(talk.texts, ',') .. ' ' .. talk.nodes[1]"), "smith.hello,Plain text.,choice.buy,choice.leave start");

    // A variable that the app changes during a walk reaches the choices that the walk offers later.
    EXPECT_EQ(fixture.lua("local poor = talk:start('start', {variables = {gold = 5}}) poor:advance() poor:advance() return #poor.choices"), "1");
    EXPECT_EQ(fixture.lua("local rich = talk:start('start', {variables = {gold = 5}}) rich:setVariable('gold', 50) rich:advance() rich:advance() return #rich.choices .. ' ' .. tostring(rich.variables.gold == 50)"), "2 true");
    EXPECT_NE(fixture.lua("talk:start('start'):setVariable('gold', print)").find("A function cannot be converted to JSON."), std::string::npos);
}

TEST(ConversationTest, CallsTheFunctionsAndRunsTheKindsOfStepsThatScriptsAdd) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        conversation = require('haylen.conversation')
        items = {lamp = 2}
        hasItem = conversation.addFunction('inventory.count', function(item) return items[item] or 0 end)
        conversation.addStepType('inventory.give', function(arguments, variables)
            items[arguments.item] = (items[arguments.item] or 0) + 1
            return {given = variables.given + 1}
        end)
        talk = conversation.newConversation({variables = {given = 0}, nodes = {start = {steps = {
            {['inventory.give'] = {item = 'rope'}, ['if'] = "inventory.count('lamp') > 1"},
            {text = 'Done.'}
        }, choices = {{text = 'Trade.', ['if'] = "inventory.count('lamp') > 0"}, {text = 'Leave.'}}}}})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local walk = talk:start('start') return walk.variables.given .. ' ' .. items.rope .. ' ' .. walk.line.text"), "1 1 Done.");
    EXPECT_EQ(fixture.lua("walk = talk:start('start') walk:advance() local before = #walk.choices items.lamp = 0 return before .. ' ' .. tostring(walk:refreshChoices()) .. ' ' .. #walk.choices .. ' ' .. walk.choices[1].text .. ' ' .. tostring(walk:refreshChoices())"), "2 true 1 Leave. false");
    EXPECT_NE(fixture.lua("hasItem:disconnect() talk:start('start')").find("The conversation calls the function \"inventory.count\", which no plugin or script adds."), std::string::npos);
    EXPECT_NE(fixture.lua("conversation.addStepType('give', function() end)").find("A kind of step of conversations needs a key of the id of its plugin, a dot and a word"), std::string::npos);
}

TEST(ConversationTest, AFunctionThatEndsAndAddsItselfAgainInsideItsOwnCallStillAnswers) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local conversation = require('haylen.conversation')
        local talk = conversation.newConversation({nodes = {start = {steps = {{text = 'Three calls.', ['if'] = 'nested.depth() == 3'}, {text = 'Lost.'}}}}})
        local depth, added = 0, nil
        local function answer()
            depth = depth + 1
            added:disconnect()
            added = conversation.addFunction('nested.depth', depth < 3 and answer or function() return 3 end)
            shown = talk:start('start').line.text
            return 3
        end
        added = conversation.addFunction('nested.depth', answer)
        text = talk:start('start').line.text
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return text .. ' ' .. shown"), "Three calls. Three calls.");
}

TEST(ConversationTest, ListenersWithoutAnOwnerEndWithTheirStateAndNeverKeepItAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        talk = require('haylen.conversation').newConversation({nodes = {start = {steps = {{text = 'one'}, {command = 'wave'}, {text = 'two'}}}}})
        heard = 0
        walk = talk:start('start')
        walk:on('command', function() heard = heard + 1 return walk end)
        walk:advance()
        collected = setmetatable({}, {__mode = 'v'})
        do
            local other = talk:start('start')
            other:on('command', function() return other end)
            collected[1] = other
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return heard"), "1");
    EXPECT_EQ(fixture.lua("collectgarbage() collectgarbage() return tostring(collected[1])"), "nil");
    EXPECT_NE(fixture.lua("talk:start('start', {seed = 1.5})").find("The option \"seed\" of \"start\" is invalid: number has no integer representation."), std::string::npos);
}

TEST(ConversationTest, FillsThePlaceholdersOfTextsThatAreNotKeys) {
    // clang-format off
    test::LuaFixture fixture({{"content/talk/smith.conversation", R"({
        "variables": {"swords": 0},
        "nodes": {
            "buy": {
                "steps": [{"set": {"swords": "swords + 1"}}, {"text": "That makes {swords} so far, {{and}} {missing}."}],
                "choices": [{"text": "Buy sword {swords}."}]
            }
        }
    })"}});
    // clang-format on
    fixture.runLua("state = require('haylen.assets').load('talk/smith.conversation'):start('buy', {seed = 1})");
    EXPECT_EQ(fixture.lua("return state.line.text .. ' | ' .. state.line.key"), "That makes 1 so far, {and} {missing}. | That makes {swords} so far, {{and}} {missing}.");
    EXPECT_EQ(fixture.lua("state:advance() return state.choices[1].text"), "Buy sword 1.");
}

} // namespace haylen::lua::conversation
