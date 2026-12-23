#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class LanguageProviderTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    void mountEditor() {
        // clang-format off
        getFixture().runLua(R"(
            ui = require('haylen.ui')
            gui = ui.mount(ui.column{
                ui.codeEditor{id = 'editor', document = 'main.lua', width = 600, height = 400, onDiagnostics = function(event) counted = event.errors end},
            }, {placement = 'screen'})
        )");
        // clang-format on
        frames(2);
        getFixture().runLua("gui:command('editor', 'focus')");
        frames(2);
    }
};

// A method that answers in the call fills the list and hears the request with its places counted from one and the character that asked, the suggestion that the person accepts replaces the word, and a provider that ends answers no more.
TEST_F(LanguageProviderTest, AnswersInTheCall) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        provider = ui.addLanguageProvider{
            language = 'lua',
            suggestionTriggers = '.',
            suggest = function(self, request)
                seen = request
                calls = (calls or 0) + 1
                return {suggestions = {{label = 'print', kind = 'function', detail = '(value)'}, {label = 'pairs', kind = 'function'}}}
            end,
        }
    )");
    // clang-format on
    mountEditor();
    type(U"pr");
    frames(2);
    EXPECT_EQ(getFixture().lua("return string.format('%s %s %d %d %s %s', seen.language, seen.document, seen.position.line, seen.position.column, seen.text, tostring(seen.trigger))"), "lua main.lua 1 2 p nil");

    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(getFixture().lua("return gui:get('editor').value"), "print");

    type(U".");
    frames(2);
    EXPECT_EQ(getFixture().lua("return seen.trigger .. ' ' .. calls"), ". 2");

    getFixture().runLua("provider:disconnect()");
    frames(2);
    type(U".");
    frames(2);
    EXPECT_EQ(getFixture().lua("return calls"), "2");
}

// A method that returns a promise answers once the promise settles, and a method that returns nothing answers once it calls the function of its last argument.
TEST_F(LanguageProviderTest, AnswersLater) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local async = require('async')
        local checked, check = async.deferred()
        diagnosed = async.promise(function()
            checked:await()
            return {diagnostics = {{line = 1, severity = 'error', message = 'Missing end.'}}}
        end)
        finish = check
        ui.addLanguageProvider{
            language = 'lua',
            diagnose = function(self, request)
                asked = request.revision
                return diagnosed
            end,
            format = function(self, request, done)
                formatting = done
            end,
        }
    )");
    // clang-format on
    mountEditor();
    type(U"x=1");
    frames(30);
    ASSERT_EQ(getFixture().lua("return type(asked)"), "number");

    getFixture().runLua("finish()");
    frames(3);
    EXPECT_EQ(getFixture().lua("return tostring(counted) .. ' ' .. gui:get('editor').diagnostics[1].message"), "1 Missing end.");

    getFixture().runLua("gui:command('editor', 'format')");
    frames(2);
    ASSERT_EQ(getFixture().lua("return tostring(formatting ~= nil)"), "true");

    getFixture().runLua("formatting({edits = {{from = {line = 1, column = 2}, to = {line = 1, column = 3}, text = ' = '}}})");
    frames(2);
    EXPECT_EQ(getFixture().lua("return gui:get('editor').value"), "x = 1");
}

// A provider needs its language and a method of a service, each method a function, and an answer that the editor cannot read reaches the error screen.
TEST_F(LanguageProviderTest, RefusesWhatItCannotRead) {
    getFixture().runLua("ui = require('haylen.ui')");
    EXPECT_NE(getFixture().lua("return select(2, pcall(ui.addLanguageProvider, {suggest = print}))").find("A language provider needs the name of its language in \"language\", such as \"lua\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("return select(2, pcall(ui.addLanguageProvider, {language = 'lua'}))").find("A language provider needs at least one of the methods"), std::string::npos);
    EXPECT_NE(getFixture().lua("return select(2, pcall(ui.addLanguageProvider, {language = 'lua', hover = 'text'}))").find("The method \"hover\" of a language provider is a string."), std::string::npos);

    getFixture().runLua("ui.addLanguageProvider{language = 'lua', suggest = function() return {suggestions = {{label = 'print', kind = 'shape'}}} end}");
    mountEditor();
    type(U"p");
    frames(2);
    ASSERT_NE(getEngine().getError(), nullptr);
    const std::string& message = getEngine().getError()->getMessage();
    EXPECT_NE(message.find("The field \"suggestions[1].kind\" is invalid: unknown value 'shape'. It takes \""), std::string::npos) << message;
}

} // namespace haylen::lua::ui
