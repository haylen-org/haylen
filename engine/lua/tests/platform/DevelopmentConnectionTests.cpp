#include <gtest/gtest.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "runtime/headless/Player.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/PushingServer.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::platform {

TEST(DevelopmentConnectionTest, AppliesPushedFilesAndRefusesPathsOutsideThePackage) {
    test::PushingServer server;
    std::vector<std::string> lines;
    std::mutex linesMutex;
    // clang-format off
    test::LogListener listener([&](haylen::core::Log::Level, std::string_view line) {
        const std::scoped_lock lock(linesMutex);
        lines.emplace_back(line);
    });
    // clang-format on

    test::LuaFixture fixture({{"source/counter.lua", "return {value = 'packaged'}"}, {"content/data.json", R"({"level": 1})"}, {"source/main.lua", "counter = require('counter')"}}, nullptr, {.developmentServer = server.getUrl()});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return counter.value") == "pushed"; }));
    EXPECT_EQ(fixture.lua("return require('haylen.assets').json('data.json').level"), "9");
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The report of the batch goes back to the server with the session and the revision it answers and its outcome.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "report"; }); }));
    const std::vector<haylen::core::Json> messages = server.getMessages();
    EXPECT_EQ(messages.front().at("type"), "hello");
    EXPECT_EQ(messages.front().at("session"), "");
    EXPECT_EQ(messages.front().at("rules"), (haylen::core::Json{{{"folder", ""}, {"extension", ".lua"}}}));
    const auto report = std::ranges::find_if(messages, [](const haylen::core::Json& message) { return message.at("type") == "report"; });
    ASSERT_NE(report, messages.end());
    EXPECT_EQ(report->at("session"), "run");
    EXPECT_EQ(report->at("revision"), 1);
    EXPECT_EQ(report->at("outcome"), "applied");
    EXPECT_EQ(report->at("modules"), haylen::core::Json::array({"source/counter.lua"}));

    // A console result that holds bytes that are not UTF-8, such as a Lua string of raw bytes, reaches the server as valid JSON with each wrong byte replaced.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "consoleResult" && message.at("id") == 2; }); }));
    const std::vector<haylen::core::Json> results = server.getMessages();
    const auto bytes = std::ranges::find_if(results, [](const haylen::core::Json& message) { return message.at("type") == "consoleResult" && message.at("id") == 2; });
    ASSERT_NE(bytes, results.end());
    EXPECT_TRUE(bytes->at("ok").get<bool>());
    EXPECT_NE(bytes->at("output").get<std::string>().find("\xEF\xBF\xBD"), std::string::npos);

    // The restart that the server asks for restarts the app, which tells the server why.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "report" && message.value("restarted", false); }); }));
    // The connection belongs to the development session, so the app that starts again keeps it and says hello only once.
    EXPECT_EQ(std::ranges::count_if(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "hello"; }), 1);
    listener.stop();
    const std::scoped_lock lock(linesMutex);
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::string& line) { return line.find("The development server sent the path \"../secret.lua\", which is not a file of the package, so it was refused.") != std::string::npos; }));
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::string& line) { return line.find("The developer restarted the app from the development server.") != std::string::npos; }));
    EXPECT_EQ(std::ranges::count_if(lines, [](const std::string& line) { return line.find("The development server sent a message that this engine does not know.") != std::string::npos; }), 5);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An app that launches another app with the address of a development server, as a runner of apps does, plays that app in development with the files the server sends, and starts again as it ships once that app quits.
TEST(DevelopmentConnectionTest, PlaysALaunchedAppInDevelopmentWithTheServerItNames) {
    test::PushingServer server;
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.tests"})");
    guest.write("source/counter.lua", "return {value = 'packaged'}");
    // clang-format off
    guest.write("source/main.lua", R"(
        local haylen = require('haylen')
        local preferences = require('haylen.preferences')
        local counter = require('counter')
        require('haylen.scene').push({update = function()
            if counter.value == 'pushed' then
                preferences.set('pushed', true)
                preferences.save()
                haylen.quit()
            end
        end})
    )");
    test::TemporaryDirectory launcher;
    launcher.write("haylen.json", R"({"name": "Launcher", "identifier": "com.haylen.app.tests"})");
    launcher.write("source/main.lua", R"(
        local haylen = require('haylen')
        local preferences = require('haylen.preferences')
        if preferences.get('pushed', false) then
            preferences.remove('pushed')
            preferences.save()
            haylen.quit({status = haylen.launched() and 1 or 7})
        else
            haylen.launch(')" + guest.getPath().generic_string() + "', {developmentServer = '" + server.getUrl() + R"('})
        end
    )");
    // clang-format on

    const test::TemporaryDirectory data;
    EXPECT_EQ(haylen::platform::headless::Player::run({.commandLine = {"haylen-headless", launcher.getPath().string()}, .frames = 600, .dataDirectory = data.getPath()}), 7);
    const std::vector<haylen::core::Json> messages = server.getMessages();
    EXPECT_TRUE(std::ranges::any_of(messages, [](const haylen::core::Json& message) { return message.at("type") == "hello"; }));
}

// An app that runs another app inside it with the address of a development server, as an editor runs the app it edits, plays that app in development with a session of its own, which takes the files the server sends while the app around it plays as it ships.
TEST(DevelopmentConnectionTest, PlaysAnEmbeddedAppInDevelopmentWithTheServerItNames) {
    test::PushingServer server;
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    guest.write("source/counter.lua", "return {value = 'packaged'}");
    // clang-format off
    guest.write("source/main.lua", R"(
        local embedded = require('haylen.embedded')
        local counter = require('counter')
        require('haylen.scene').push({update = function(self)
            if counter.value == 'pushed' and not self.sent then
                self.sent = true
                embedded.send('counter', {value = counter.value})
            end
        end})
    )");
    // clang-format on

    test::LuaFixture fixture;
    const std::string refused = fixture.lua("return select(2, pcall(require('haylen.embedded').newRuntime, '" + guest.getPath().generic_string() + "', {developmentServer = 'http://192.168.0.10:8000/'}))");
    EXPECT_NE(refused.find("The development server \"http://192.168.0.10:8000/\" is not an address that starts with \"ws://\" or \"wss://\"."), std::string::npos);

    fixture.runLua("app = require('haylen.embedded').newRuntime('" + guest.getPath().generic_string() + "', {developmentServer = '" + server.getUrl() + "'})");
    fixture.runLua("app:on('message', function(name, data) heard = data.value end)");
    fixture.runLua("app:start()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return heard") == "pushed"; }));
    EXPECT_EQ(fixture.engine().getDevelopmentSession(), nullptr);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::platform
