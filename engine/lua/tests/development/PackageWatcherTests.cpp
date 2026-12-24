#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "development/PackageEditTest.hpp"
#include "haylen/io/PackageWatcher.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::development {

class PackageWatcherTest : public PackageEditTest {
  protected:
    // Appends to a file the way an editor or a copy that still writes it does, so its size moves whatever the resolution of the file times.
    static void append(const std::filesystem::path& file) {
        std::ofstream stream(file, std::ios::app);
        stream << ' ';
        ASSERT_TRUE(stream) << "The test could not append to \"" << file.generic_string() << "\".";
    }
};

TEST_F(PackageWatcherTest, ReportsAddedChangedAndRemovedFiles) {
    const test::TemporaryDirectory directory;
    directory.write("haylen.json", "{}");
    directory.write("source/main.lua", "print(1)");
    directory.write("content/a.json", "{}");
    directory.write("native/android/App.kt", "");
    directory.write("plugins/ads/plugin.json", "{}");
    directory.write("plugins/ads/source/init.lua", "return {}");
    directory.write("plugins/ads/android/build.gradle.kts", "");
    haylen::io::PackageWatcher watcher(directory.getPath());
    watcher.setRules({{.folder = "", .extension = ".lua"}});
    EXPECT_TRUE(watcher.scan().empty());

    // Only `haylen.json`, the index of the ids of the assets, `source`, `content` and the manifests, sources and content of plugins belong to the package, so files next to them and the native parts of plugins never count.
    directory.write("content/b.json", "[]");
    directory.write("README.md", "# Notes");
    directory.write("haylen-asset-ids.json", "{}");
    directory.write("native/web/app.js", "");
    directory.write("plugins/README.md", "# Plugins");
    directory.write("plugins/ads/android/src/main/AndroidManifest.xml", "");
    directory.write("plugins/ads/source/banner.lua", "return {}");
    touch(directory.getPath() / "source/main.lua", 5);
    touch(directory.getPath() / "haylen.json", 5);
    touch(directory.getPath() / "plugins/ads/plugin.json", 5);
    ASSERT_TRUE(std::filesystem::remove(directory.getPath() / "content/a.json"));
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"content/a.json", "content/b.json", "haylen-asset-ids.json", "haylen.json", "plugins/ads/plugin.json", "plugins/ads/source/banner.lua", "source/main.lua"}));
    EXPECT_TRUE(watcher.scan().empty());
}

TEST_F(PackageWatcherTest, IgnoresHiddenAndBackupFilesAndSourcesWithoutARule) {
    const test::TemporaryDirectory directory;
    directory.write("haylen.json", "{}");
    directory.write("source/main.lua", "");
    directory.write("plugins/ads/plugin.json", "{}");
    haylen::io::PackageWatcher watcher(directory.getPath());
    watcher.setRules({{.folder = "", .extension = ".lua"}});

    // Editors write swap, backup and lock files next to the file they save, which must never restart the app.
    directory.write("source/.level.lua.swp", "swap");
    directory.write("source/level.lua~", "backup");
    directory.write("source/#level.lua#", "autosave");
    directory.write("source/level.lua.orig", "merge");
    directory.write("source/notes.txt", "notes");
    directory.write("source/.cache/level.lua", "cache");
    directory.write("content/.cache", "cache");
    directory.write("content/hero.png.tmp", "half");
    directory.write("plugins/ads/source/notes.md", "notes");
    directory.write("source/level.lua", "return {}");
    directory.write("content/hero.png", "png");
    directory.write("plugins/ads/source/banner.lua", "return {}");
    directory.write("plugins/ads/content/banner.png", "png");
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"content/hero.png", "plugins/ads/content/banner.png", "plugins/ads/source/banner.lua", "source/level.lua"}));

    EXPECT_TRUE(haylen::io::PackageWatcher::isWatched("haylen.json"));
    EXPECT_TRUE(haylen::io::PackageWatcher::isWatched("plugins/ads/plugin.json"));
    EXPECT_FALSE(haylen::io::PackageWatcher::isWatched("plugins/ads/android/build.gradle.kts"));
    EXPECT_FALSE(haylen::io::PackageWatcher::isWatched("plugins/README.md"));
    EXPECT_FALSE(haylen::io::PackageWatcher::isWatched("native/web/app.js"));
    EXPECT_FALSE(haylen::io::PackageWatcher::isWatched("source/.level.lua.swp"));
}

TEST_F(PackageWatcherTest, WaitsForFilesToSettle) {
    const test::TemporaryDirectory directory;
    directory.write("content/level.json", "{}");
    int waits = 0;
    // clang-format off
    haylen::io::PackageWatcher watcher(directory.getPath(), [&directory, &waits] {
        ++waits;
        if (waits == 1) {
            append(directory.getPath() / "content/level.json");
            append(directory.getPath() / "content/added.json");
        }
    });
    // clang-format on

    // A file that grows while the scan waits is still being written, so the scan leaves it for later, whether it changes or is new, and the next scan reports it once it held still.
    append(directory.getPath() / "content/level.json");
    append(directory.getPath() / "content/added.json");
    EXPECT_TRUE(watcher.scan().empty());
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"content/added.json", "content/level.json"}));
    EXPECT_TRUE(watcher.scan().empty());
    EXPECT_EQ(waits, 2);
}

// The rules of a language arrive once its app loads, so a file saved before them counts then, and the files of rules that went away stop counting at once.
TEST_F(PackageWatcherTest, WatchesTheFilesOfItsRulesWithTheChangesFromBeforeTheRules) {
    const test::TemporaryDirectory directory;
    directory.write("haylen.json", "{}");
    directory.write("source/scripts/player.cs", "class Player {}");
    directory.write("plugins/maps/source/route.cs", "class Route {}");
    haylen::io::PackageWatcher watcher(directory.getPath());
    EXPECT_TRUE(watcher.scan().empty());
    append(directory.getPath() / "source/scripts/player.cs");
    EXPECT_TRUE(watcher.scan().empty());
    watcher.setRules({{.folder = "", .extension = ".cs"}});
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"source/scripts/player.cs"}));
    EXPECT_TRUE(watcher.scan().empty());

    append(directory.getPath() / "source/scripts/player.cs");
    append(directory.getPath() / "plugins/maps/source/route.cs");
    directory.write("source/scripts/.player.cs.swp", "swap");
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"plugins/maps/source/route.cs", "source/scripts/player.cs"}));

    watcher.setRules({{.folder = "source/scripts", .extension = ""}});
    EXPECT_TRUE(watcher.scan().empty());
    append(directory.getPath() / "source/scripts/player.cs");
    append(directory.getPath() / "plugins/maps/source/route.cs");
    EXPECT_EQ(watcher.scan(), (std::vector<std::string>{"source/scripts/player.cs"}));

    EXPECT_TRUE(haylen::io::PackageWatcher::matches({.folder = "source/scripts", .extension = ".cs"}, "source/scripts/enemies/bat.cs"));
    EXPECT_FALSE(haylen::io::PackageWatcher::matches({.folder = "source/scripts", .extension = ".cs"}, "source/scripts/player.cs~"));
    EXPECT_FALSE(haylen::io::PackageWatcher::matches({.folder = "source/scripts", .extension = ".cs"}, "source/scriptsextra/player.cs"));
}

} // namespace haylen::lua::development
