#include <gtest/gtest.h>

#include <lua.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "development/PackageEditTest.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/Player.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::development {

class HotReloadPluginTest : public PackageEditTest {
  protected:
    // Scans run on the I/O pool, so a watched engine runs frames until what a scan found reached it. The player plays the folder in development, as it does with "--dev", and the frames run on the engine itself, so a test reads a restart that a change asks for before the player acts on it.
    class WatchedEngine final {
      public:
        explicit WatchedEngine(const std::filesystem::path& folder, std::unique_ptr<haylen::core::Application> application = std::make_unique<test::TestApplication>(nullptr)) : fixture({}, std::move(application), {.development = true, .folder = folder}) {}

        [[nodiscard]] haylen::core::Engine& get() {
            return fixture.engine();
        }

        bool runUntil(const std::function<bool()>& condition) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (!condition() && std::chrono::steady_clock::now() < deadline) {
                fixture.engine().frame(0.1);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }

            return condition();
        }

      private:
        test::EngineFixture fixture;
    };
};

// A changed font file and a changed sound file change in place: the font asset takes the new file and lays its text out again, and the sound plays the new samples from its next voice on.
TEST_F(HotReloadPluginTest, ReloadsFontsAndSoundsInPlace) {
    test::LuaFixture fixture({{"source/main.lua", ""}}, nullptr, {.development = true});
    fixture.package().setFile("content/fonts/title.ttf", test::FontCollection::read("lilita-one-regular.ttf"));
    fixture.package().setFile("content/sounds/beep.wav", test::TestFiles::wav(22050, 1, std::vector<float>(2205, 0.5F)));
    fixture.runLua("require('haylen.graphics').addFontFamily('title', require('haylen.assets').font('fonts/title.ttf')) beep = require('haylen.assets').load('sounds/beep.wav')");
    fixture.frames(1);
    haylen::core::Engine& engine = fixture.engine();
    const std::shared_ptr<haylen::text::Font> font = engine.getAssets().load<std::shared_ptr<haylen::text::Font>>("font", "fonts/title.ttf");
    const std::uint64_t revision = font->getRevision();
    const haylen::math::Vec2 before = font->measure("Hello", {.size = 32.0F});
    haylen::core::Json report;
    const haylen::core::Connection connection = engine.getService<haylen::platform::HotReloadPlugin>().reloaded.connect([&report](const haylen::platform::HotReloadPlugin::Report& value) { report = value.toJson(); });

    fixture.package().setFile("content/fonts/title.ttf", test::FontCollection::read("crimson-text-regular.ttf"));
    fixture.package().setFile("content/sounds/beep.wav", test::TestFiles::wav(22050, 1, std::vector<float>(22050, 0.5F)));
    const std::vector<std::string> changed{"content/fonts/title.ttf", "content/sounds/beep.wav"};
    fixture.developmentSession().addChanges(changed, 1);
    fixture.frames(2);

    EXPECT_FALSE(engine.isRestartRequested());
    ASSERT_TRUE(report.contains("files"));
    for (const haylen::core::Json& file : report.at("files")) {
        EXPECT_EQ(file.at("change"), "inPlace") << file.dump();
    }

    EXPECT_EQ(font->getRevision(), revision + 1U);
    EXPECT_EQ(engine.getAssets().load<std::shared_ptr<haylen::text::Font>>("font", "fonts/title.ttf"), font);
    EXPECT_NE(font->measure("Hello", {.size = 32.0F}).x, before.x);
    EXPECT_EQ(fixture.lua("return string.format('%.1f', beep.duration)"), "1.0");
}

// A changed index of the ids of the assets takes effect for the next load by an id, and an index that does not read keeps the ids before it.
TEST_F(HotReloadPluginTest, ReadsTheIdsOfTheAssetsAgain) {
    test::LuaFixture fixture({{"source/main.lua", ""}, {"content/units/tank.txt", "Tank"}, {"content/units/jeep.txt", "Jeep"}, {"haylen-asset-ids.json", R"({"ids": {"car": "units/tank.txt"}})"}}, nullptr, {.development = true});
    fixture.frames(1);
    haylen::core::Engine& engine = fixture.engine();
    EXPECT_EQ(fixture.lua("return require('haylen.assets').text('id:car')"), "Tank");
    haylen::core::Json report;
    const haylen::core::Connection connection = engine.getService<haylen::platform::HotReloadPlugin>().reloaded.connect([&report](const haylen::platform::HotReloadPlugin::Report& value) { report = value.toJson(); });
    const std::vector<std::string> changed{"haylen-asset-ids.json"};

    const std::string moved = R"({"ids": {"car": "units/jeep.txt"}})";
    fixture.package().setFile("haylen-asset-ids.json", std::vector<std::uint8_t>(moved.begin(), moved.end()));
    fixture.developmentSession().addChanges(changed, 1);
    fixture.frames(2);
    EXPECT_FALSE(engine.isRestartRequested());
    ASSERT_TRUE(report.contains("files"));
    EXPECT_EQ(report.at("files").at(0).at("change"), "nextLoad");
    EXPECT_EQ(fixture.lua("return require('haylen.assets').text('id:car')"), "Jeep");

    const std::string damaged = R"({"ids": {"-car": "units/tank.txt"}})";
    fixture.package().setFile("haylen-asset-ids.json", std::vector<std::uint8_t>(damaged.begin(), damaged.end()));
    fixture.developmentSession().addChanges(changed, 2);
    fixture.frames(2);
    EXPECT_EQ(report.at("files").at(0).at("change"), "rejected");
    EXPECT_EQ(fixture.lua("return require('haylen.assets').text('id:car')"), "Jeep");
}

// A handler of a script answers the change of the files of its rule with its reason, an error or an answer that names no change rejects the file, and the files go back to the rules of hot reload once the handler leaves.
TEST_F(HotReloadPluginTest, AHandlerOfAScriptDecidesHowTheFilesOfItsRuleReload) {
    test::LuaFixture fixture({{"source/main.lua", ""}, {"content/levels/one.level", "1"}}, nullptr, {.development = true});
    fixture.frames(1);
    haylen::core::Engine& engine = fixture.engine();
    haylen::core::Json report;
    const haylen::core::Connection connection = engine.getService<haylen::platform::HotReloadPlugin>().reloaded.connect([&report](const haylen::platform::HotReloadPlugin::Report& value) { report = value.toJson(); });
    // clang-format off
    fixture.runLua(R"(
        answer = 'nextLoad'
        seen = {}
        connection = require('haylen.hotReload').addHandler({folder = 'content/levels', extension = '.level'}, function(path)
            seen[#seen + 1] = path
            if answer == 'fail' then
                error('The level does not parse.')
            end
            return answer, 'The level builds again.'
        end)
    )");
    // clang-format on
    const std::vector<std::string> changed{"content/levels/one.level"};

    fixture.developmentSession().addChanges(changed, 1);
    fixture.frames(2);
    ASSERT_TRUE(report.contains("files"));
    EXPECT_EQ(report.at("files").at(0).at("change"), "nextLoad");
    EXPECT_EQ(report.at("files").at(0).at("reason"), "The level builds again.");
    EXPECT_EQ(fixture.lua("return seen[1]"), "content/levels/one.level");

    fixture.runLua("answer = 'fail'");
    fixture.developmentSession().addChanges(changed, 2);
    fixture.frames(2);
    EXPECT_EQ(report.at("files").at(0).at("change"), "rejected");
    EXPECT_NE(report.at("files").at(0).at("reason").get<std::string>().find("The level does not parse."), std::string::npos);
    EXPECT_EQ(engine.getError(), nullptr);

    fixture.runLua("answer = 'ignored'");
    fixture.developmentSession().addChanges(changed, 3);
    fixture.frames(2);
    EXPECT_EQ(report.at("files").at(0).at("change"), "rejected");

    fixture.runLua("connection:disconnect()");
    fixture.developmentSession().addChanges(changed, 4);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return #seen"), "3");
    EXPECT_NE(report.at("files").at(0).at("reason"), "The level builds again.");

    EXPECT_EQ(fixture.lua("local ok, message = pcall(require('haylen.hotReload').addHandler, {folder = 'native/web'}, function() end) return not ok and message:find('is not part of the package', 1, true) ~= nil"), "true");
}

// The Lua application names the files of its language, so a saved script restarts the app, while assets reload in place.
TEST_F(HotReloadPluginTest, RestartsForScriptsAndReloadsAssets) {
    const test::TemporaryDirectory directory;
    directory.write("hot/haylen.json", R"({"name": "Hot"})");
    directory.write("hot/source/main.lua", "");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(2, 2, 0xFFFFFFFFU)));

    std::vector<std::string> log;
    std::mutex logMutex;
    // clang-format off
    test::LogListener listener([&](haylen::core::Log::Level, std::string_view line) {
        const std::scoped_lock lock(logMutex);
        log.emplace_back(line);
    });
    const auto logged = [&](std::string_view text) {
        const std::scoped_lock lock(logMutex);
        return std::ranges::any_of(log, [text](const std::string& line) { return line.find(text) != std::string::npos; });
    };
    // clang-format on

    WatchedEngine watched(directory.getPath() / "hot", std::make_unique<lua::Application>());
    haylen::core::Engine& engine = watched.get();
    EXPECT_TRUE(engine.getService<haylen::platform::HotReloadPlugin>().isActive());
    const haylen::graphics::Texture tile = engine.getAssets().load<haylen::graphics::Texture>("texture", "tile.png");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(6, 6, 0xFFFFFFFFU)));
    touch(directory.getPath() / "hot/content/tile.png", 5);
    EXPECT_TRUE(watched.runUntil([&] { return tile.getWidth() == 6; }));
    EXPECT_FALSE(engine.isRestartRequested());

    directory.write("hot/content/tile.png", "half written");
    touch(directory.getPath() / "hot/content/tile.png", 10);
    EXPECT_TRUE(watched.runUntil([&] { return logged("tile.png\" could not be reloaded yet"); }));
    EXPECT_EQ(engine.getError(), nullptr);
    EXPECT_EQ(tile.getWidth(), 6);

    // Files next to the package never count, which the scan that reloads the tile again shows.
    directory.write("hot/README.md", "Not part of the package.");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(3, 3, 0xFFFFFFFFU)));
    touch(directory.getPath() / "hot/content/tile.png", 15);
    EXPECT_TRUE(watched.runUntil([&] { return tile.getWidth() == 3; }));
    EXPECT_FALSE(engine.isRestartRequested());

    directory.write("hot/source/main.lua", "-- edited");
    touch(directory.getPath() / "hot/source/main.lua", 5);
    EXPECT_TRUE(watched.runUntil([&] { return engine.isRestartRequested(); }));
    listener.stop();
}

TEST_F(HotReloadPluginTest, ReloadsTheLuaOfAPluginInPlace) {
    const test::TemporaryDirectory directory;
    directory.write("hot/haylen.json", R"({"name": "Hot", "plugins": {"ads": {}}})");
    directory.write("hot/source/main.lua", "ads = require('ads')");
    directory.write("hot/plugins/ads/plugin.json", R"({"contract": 1, "id": "ads", "version": "1.0.0", "platforms": ["ios"]})");
    directory.write("hot/plugins/ads/source/init.lua", "return {show = function() return 'v1' end}");
    WatchedEngine watched(directory.getPath() / "hot", std::make_unique<lua::Application>());
    lua_State* L = watched.get().getService<lua::ScriptPlugin>().getState();
    // clang-format off
    const auto shows = [L] {
        lua_getglobal(L, "ads");
        lua_getfield(L, -1, "show");
        lua_call(L, 0, 1);
        std::string result = lua_tostring(L, -1);
        lua_pop(L, 2);
        return result;
    };
    // clang-format on

    // The native part of a plugin is no Lua, so only the edited module of the plugin changes, in place.
    directory.write("hot/plugins/ads/android/build.gradle.kts", "plugins {}");
    directory.write("hot/plugins/ads/source/init.lua", "return {show = function() return 'v2' end}");
    touch(directory.getPath() / "hot/plugins/ads/source/init.lua", 5);
    EXPECT_TRUE(watched.runUntil([&shows] { return shows() == "v2"; }));
    EXPECT_FALSE(watched.get().isRestartRequested());
}

TEST_F(HotReloadPluginTest, IgnoresTheFilesOfEditors) {
    const test::TemporaryDirectory directory;
    directory.write("hot/haylen.json", R"({"name": "Hot"})");
    directory.write("hot/source/main.lua", "");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(2, 2, 0xFFFFFFFFU)));
    WatchedEngine watched(directory.getPath() / "hot");
    const haylen::graphics::Texture tile = watched.get().getAssets().load<haylen::graphics::Texture>("texture", "tile.png");

    // The tile that reloads shows that a scan saw the files the editor wrote before it.
    directory.write("hot/source/.main.lua.swp", "swap");
    directory.write("hot/source/main.lua~", "backup");
    directory.write("hot/source/notes.txt", "notes");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(5, 5, 0xFFFFFFFFU)));
    touch(directory.getPath() / "hot/content/tile.png", 5);
    EXPECT_TRUE(watched.runUntil([&tile] { return tile.getWidth() == 5; }));
    EXPECT_FALSE(watched.get().isRestartRequested());
}

TEST_F(HotReloadPluginTest, ScansWhileTheAppIsHalted) {
    const test::TemporaryDirectory directory;
    directory.write("hot/haylen.json", R"({"name": "Hot", "lifecycle": {"halt": "inactive"}})");
    directory.write("hot/source/main.lua", "");
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(2, 2, 0xFFFFFFFFU)));
    WatchedEngine watched(directory.getPath() / "hot");
    haylen::core::Engine& engine = watched.get();
    const haylen::graphics::Texture tile = engine.getAssets().load<haylen::graphics::Texture>("texture", "tile.png");

    // The editor takes the focus, which halts an app that pauses on focus loss, and the files it saves still reach the app.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    ASSERT_TRUE(engine.isHalted());
    directory.write("hot/content/tile.png", toText(test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU)));
    touch(directory.getPath() / "hot/content/tile.png", 5);
    EXPECT_TRUE(watched.runUntil([&tile] { return tile.getWidth() == 4; }));
}

TEST_F(HotReloadPluginTest, StaysIdleForShippedApps) {
    test::LuaFixture fixture;
    EXPECT_FALSE(fixture.engine().getService<haylen::platform::HotReloadPlugin>().isActive());
    EXPECT_EQ(haylen::platform::Player::getDevelopmentSession(), nullptr);
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    fixture.engine().requestRestart();
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(HotReloadPluginTest, KeepsChangesThatArriveDuringARestart) {
    test::LuaFixture fixture({}, nullptr, {.development = true});
    haylen::platform::DevelopmentSession& session = fixture.developmentSession();

    // The session belongs to the player, so a change queued while the engine is replaced reaches the next engine.
    fixture.engine().requestRestart();
    const std::vector<std::string> changed{"haylen.json"};
    session.addChanges(changed, 1);
    fixture.restart();
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The frame runs on the engine itself, so the restart that the change asks for stays for the test to read.
    fixture.engine().frame(1.0 / 60.0);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
    EXPECT_TRUE(session.takeChanges().paths.empty());
}

TEST_F(HotReloadPluginTest, RestartsFromAFailedAppWhenHaylenJsonChanges) {
    const test::TemporaryDirectory directory;
    directory.write("broken/haylen.json", R"({"name": "Broken", "window": {"widht": 100}})");
    directory.write("broken/source/main.lua", "");

    // The player plays an app whose configuration fails with defaults and an application that shows the reason, and the app still restarts once the file is fixed.
    WatchedEngine watched(directory.getPath() / "broken");
    haylen::core::Engine& engine = watched.get();
    ASSERT_NE(engine.getError(), nullptr);
    EXPECT_TRUE(engine.getService<haylen::platform::HotReloadPlugin>().isActive());

    directory.write("broken/haylen.json", R"({"name": "Broken", "window": {"width": 100}})");
    touch(directory.getPath() / "broken/haylen.json", 5);
    EXPECT_TRUE(watched.runUntil([&engine] { return engine.isRestartRequested(); }));
}

} // namespace haylen::lua::development
