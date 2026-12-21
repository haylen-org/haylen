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

// A function that answers in the call fills the list and hears the request with its places counted from one and the character that asked, the suggestion that the person accepts replaces the word, and a provider that ends answers no more.
TEST_F(LanguageProviderTest, AnswersInTheCall) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        provider = ui.addLanguageProvider{
            language = 'lua',
            suggestionTriggers = '.',
            suggest = function(request)
                seen = request
                calls = (calls or 0) + 1
                return {{label = 'print', kind = 'function', detail = '(value)'}, {label = 'pairs', kind = 'function'}}
            end,
        }
    )");
    // clang-format on
    mountEditor();
    type(U"pr");
    frames(2);
    EXPECT_EQ(getFixture().lua("return string.format('%s %s %d %d %s %s', seen.language, seen.document, seen.line, seen.column, seen.text, tostring(seen.trigger))"), "lua main.lua 1 2 p nil");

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

// A function that answers with a promise answers once the promise settles, and the editor hears the diagnostics it gives.
TEST_F(LanguageProviderTest, AnswersWithAPromise) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local async = require('async')
        diagnosed, resolve = async.deferred()
        ui.addLanguageProvider{
            language = 'lua',
            diagnose = function(request)
                asked = request.revision
                return diagnosed
            end,
        }
    )");
    // clang-format on
    mountEditor();
    frames(30);
    ASSERT_EQ(getFixture().lua("return type(asked)"), "number");

    getFixture().runLua("resolve({{line = 1, severity = 'error', message = 'Missing end.'}})");
    frames(3);
    EXPECT_EQ(getFixture().lua("return tostring(counted) .. ' ' .. gui:get('editor').diagnostics[1].message"), "1 Missing end.");
}

// A provider needs its language and a function, and an answer that the editor cannot read reaches the error screen with a sentence that names the language.
TEST_F(LanguageProviderTest, RefusesWhatItCannotRead) {
    getFixture().runLua("ui = require('haylen.ui')");
    EXPECT_NE(getFixture().lua("return select(2, pcall(ui.addLanguageProvider, {suggest = print}))").find("A language provider needs the name of its language in \"language\", such as \"lua\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("return select(2, pcall(ui.addLanguageProvider, {language = 'lua'}))").find("A language provider needs at least one of the functions"), std::string::npos);

    getFixture().runLua("ui.addLanguageProvider{language = 'lua', suggest = function() return {{kind = 'function'}} end}");
    mountEditor();
    type(U"p");
    frames(2);
    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string(getEngine().getError()->what()).find("The language provider of \"lua\" gives a suggestion without a \"label\"."), std::string::npos);
}

} // namespace haylen::lua::ui
