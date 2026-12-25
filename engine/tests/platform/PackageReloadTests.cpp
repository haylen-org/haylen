#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/PackageEditFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/WatchedEngine.hpp"

namespace haylen::platform {

class PackageReloadTest : public test::PackageEditFixture {};

TEST_F(PackageReloadTest, ScansWhileTheAppIsHalted) {
    const test::TemporaryDirectory directory;
    directory.write("hot/haylen.json", R"({"name": "Hot", "lifecycle": {"halt": "inactive"}})");
    directory.write("hot/source/main.lua", "");
    directory.write("hot/content/tile.png", test::TestFiles::toText(test::TestFiles::pngImage(2, 2, 0xFFFFFFFFU)));
    test::WatchedEngine watched(directory.getPath() / "hot");
    core::Engine& engine = watched.get();
    const graphics::Texture tile = engine.getAssets().load<graphics::Texture>("texture", "tile.png");

    // The editor takes the focus, which halts an app that pauses on focus loss, and the files it saves still reach the app.
    engine.handleEvent({.type = Event::Type::FocusLost});
    ASSERT_TRUE(engine.isHalted());
    directory.write("hot/content/tile.png", test::TestFiles::toText(test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU)));
    touch(directory.getPath() / "hot/content/tile.png", 5);
    EXPECT_TRUE(watched.runUntil([&tile] { return tile.getWidth() == 4; }));
}

TEST_F(PackageReloadTest, KeepsChangesThatArriveDuringARestart) {
    test::EngineFixture fixture({}, nullptr, {.development = true});
    DevelopmentSession& session = fixture.developmentSession();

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

TEST_F(PackageReloadTest, RestartsFromAFailedAppWhenHaylenJsonChanges) {
    const test::TemporaryDirectory directory;
    directory.write("broken/haylen.json", R"({"name": "Broken", "window": {"widht": 100}})");
    directory.write("broken/source/main.lua", "");

    // The player plays an app whose configuration fails with defaults and an application that shows the reason, and the app still restarts once the file is fixed.
    test::WatchedEngine watched(directory.getPath() / "broken");
    core::Engine& engine = watched.get();
    ASSERT_NE(engine.getError(), nullptr);
    EXPECT_TRUE(engine.getService<HotReloadPlugin>().isActive());

    directory.write("broken/haylen.json", R"({"name": "Broken", "window": {"width": 100}})");
    touch(directory.getPath() / "broken/haylen.json", 5);
    EXPECT_TRUE(watched.runUntil([&engine] { return engine.isRestartRequested(); }));
}

} // namespace haylen::platform
