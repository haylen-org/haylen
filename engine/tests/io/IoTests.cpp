#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>
#include <zip.h>

#include "haylen/core/AppConfig.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "io/CompositePackage.hpp"
#include "io/OverlayPackage.hpp"
#include "support/AllocationTracker.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"
#include "support/ZipArchives.hpp"

namespace haylen::io {

TEST(PathTest, NormalizesRelativePaths) {
    EXPECT_EQ(Path::normalize("a/./b//c"), "a/b/c");
    EXPECT_EQ(Path::normalize("a\\b\\..\\c"), "a/c");
    EXPECT_EQ(Path::normalize(""), "");
    EXPECT_THROW(static_cast<void>(Path::normalize("/etc/passwd")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::normalize("C:/windows")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::normalize("../secret")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::normalize("a/../../b")), std::invalid_argument);
}

TEST(PathTest, BuildsAssetPathsAndParts) {
    EXPECT_EQ(Path::asset("maps/island.tmj"), "content/maps/island.tmj");
    EXPECT_THROW(static_cast<void>(Path::asset("")), std::invalid_argument);
    EXPECT_EQ(Path::extension("maps/island.tmj"), ".tmj");
    EXPECT_EQ(Path::extension("folder.v2/readme"), "");
    EXPECT_EQ(Path::extension("readme"), "");
    EXPECT_TRUE(Path::isSuffix(".tinyc"));
    EXPECT_FALSE(Path::isSuffix("."));
    EXPECT_FALSE(Path::isSuffix("tinyc"));
    EXPECT_FALSE(Path::isSuffix(".tiny.c"));
    EXPECT_EQ(Path::directory("maps/tiles/a.png"), "maps/tiles");
    EXPECT_EQ(Path::directory("a.png"), "");
    EXPECT_EQ(Path::join("maps", "../tilesets/t.tsj"), "tilesets/t.tsj");
    EXPECT_EQ(Path::join("", "a/b"), "a/b");
    EXPECT_EQ(Path::plugin("cloud-analytics", Path::kPluginManifestFile), "plugins/cloud-analytics/plugin.json");
    EXPECT_EQ(Path::plugin("ads", "source/init.lua"), "plugins/ads/source/init.lua");
    EXPECT_TRUE(Path::isInside("maps/a.tmj", "maps"));
    EXPECT_TRUE(Path::isInside("maps/a.tmj", ""));
    EXPECT_FALSE(Path::isInside("mapsx/a.tmj", "maps"));
    EXPECT_FALSE(Path::isInside("maps", "maps"));
}

// The address of a file of a file system of a plugin keeps its form, since only that file system knows what it means, while every package path is normalized.
TEST(PathTest, KeepsTheAddressesOfFileSystemsOfPlugins) {
    EXPECT_EQ(Path::scheme("content://media/external/images/12"), "content");
    EXPECT_EQ(Path::scheme("picked-file://shots/a.png"), "picked-file");
    EXPECT_EQ(Path::scheme("maps/island.tmj"), "");
    EXPECT_EQ(Path::scheme("Content://x"), "");
    EXPECT_EQ(Path::scheme("maps/a://b"), "");
    EXPECT_EQ(Path::asset("content://media/external/images/12"), "content://media/external/images/12");
    EXPECT_EQ(Path::normalizeAsset("picked://shots//../a.png"), "picked://shots//../a.png");
    EXPECT_EQ(Path::normalizeAsset("maps/./a.png"), "maps/a.png");
    EXPECT_TRUE(Path::isScheme("picked+v2.file"));
    EXPECT_FALSE(Path::isScheme("2picked"));
    EXPECT_FALSE(Path::isScheme(""));
}

// A file that another one names lies beside it, also in the storage of the app, on a server and in the content of a plugin, which it never leaves.
TEST(PathTest, FindsTheFilesThatAFileNamesBesideIt) {
    EXPECT_EQ(Path::directory("storage://forest.tmj"), "storage://");
    EXPECT_EQ(Path::directory("storage://levels/forest.tmj"), "storage://levels");
    EXPECT_EQ(Path::directory("https://example.com/forest.tmj"), "https://example.com");
    EXPECT_EQ(Path::join("storage://", "trees.tsj"), "storage://trees.tsj");
    EXPECT_EQ(Path::join("storage://levels", "../tiles/./trees.tsj"), "storage://tiles/trees.tsj");
    EXPECT_EQ(Path::join("https://example.com", "trees.tsj"), "https://example.com/trees.tsj");
    EXPECT_EQ(Path::join("https://example.com/levels", "../trees.tsj"), "https://example.com/trees.tsj");
    EXPECT_EQ(Path::join("@ocean-kit/models", "../images/sand.png"), "@ocean-kit/images/sand.png");
    EXPECT_THROW(static_cast<void>(Path::join("storage://levels", "../../trees.tsj")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::join("https://example.com", "../other.org/trees.tsj")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::join("@ocean-kit", "../images/hero.png")), std::invalid_argument);
}

// The prefix of a plugin reaches only the content folder of that plugin, so no path of an asset climbs into its manifest, its Lua modules or another plugin.
TEST(PathTest, NamesTheContentOfPlugins) {
    EXPECT_EQ(Path::asset("@ocean-kit/models/buoy.glb"), "plugins/ocean-kit/content/models/buoy.glb");
    EXPECT_EQ(Path::assetFolder("@ocean-kit"), "plugins/ocean-kit/content");
    EXPECT_EQ(Path::normalizeAsset("@ocean-kit/models/./buoy.glb"), "@ocean-kit/models/buoy.glb");
    EXPECT_EQ(Path::getAssetPlugin("@ocean-kit/models/buoy.glb"), "ocean-kit");
    EXPECT_EQ(Path::getAssetPlugin("models/buoy.glb"), "");
    EXPECT_EQ(Path::findAsset("plugins/ocean-kit/content/models/buoy.glb"), "@ocean-kit/models/buoy.glb");
    EXPECT_EQ(Path::findAsset("content/models/boat.glb"), "models/boat.glb");
    EXPECT_EQ(Path::findAsset("plugins/ocean-kit/source/init.lua"), "");
    EXPECT_EQ(Path::findAsset("plugins/ocean-kit/content"), "");
    EXPECT_TRUE(Path::isContent("plugins/ocean-kit/content"));
    EXPECT_TRUE(Path::isContent("content/models/boat.glb"));
    EXPECT_FALSE(Path::isContent("plugins/ocean-kit/plugin.json"));
    EXPECT_THROW(static_cast<void>(Path::asset("@ocean-kit")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::asset("@ocean-kit/../plugin.json")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::asset("@../content/a.png")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Path::normalizeAsset("@Ocean/a.png")), std::invalid_argument);
}

// The tooling tests the same cases of `engine/tests/data/path-patterns.json`, so the rules of `content.delivery`, which the engine reads, and those of `textures` and `models`, which the tooling reads, match alike.
TEST(PathTest, MatchesThePatternsThatTheToolingMatches) {
    const core::Json cases = core::Json::parse(test::TestFiles::readText(test::TestPaths::getData() / "path-patterns.json"));
    ASSERT_FALSE(cases.empty());
    for (const core::Json& entry : cases) {
        const std::string pattern = entry.at("pattern").get<std::string>();
        const std::string path = entry.at("path").get<std::string>();
        EXPECT_EQ(Path::matches(pattern, path), entry.at("matches").get<bool>()) << pattern << " and " << path;
    }
}

// Runs each test on every source of a package, which names its run of the test.
class PackageTest : public ::testing::TestWithParam<std::string> {
  public:
    [[nodiscard]] static std::string nameSource(const ::testing::TestParamInfo<std::string>& info) {
        return info.param;
    }

  protected:
    std::unique_ptr<Package> makePackage() {
        const std::map<std::string, std::string> files = {
            {"haylen.json", R"({"plugins": {"ads": {"parameters": {"testMode": true}}}})"}, {"source/main.lua", "print('hi')"}, {"content/maps/island.tmj", "{\"width\": 2}"}, {"content/audio/hit.ogg", "OggS"}, {"plugins/ads/plugin.json", R"({"contract": 1, "id": "ads", "version": "1.0.0", "platforms": ["ios"]})"}, {"plugins/ads/source/init.lua", "return {}"},
        };

        if (GetParam() == "directory") {
            for (const auto& [path, content] : files) {
                directory.write(path, content);
            }

            return Package::open(directory.getPath());
        }

        if (GetParam() == "zipFile") {
            const std::vector<std::uint8_t> archive = makeZip(files);
            directory.write("app.zip", std::string(archive.begin(), archive.end()));
            return Package::open(directory.getPath() / "app.zip");
        }

        if (GetParam() == "zipMemory") {
            return Package::openZip(makeZip(files), "memory.zip", "https://example.com/apps/memory.zip");
        }

        std::map<std::string, std::vector<std::uint8_t>> contents;
        for (const auto& [path, content] : files) {
            contents.emplace(path, test::TestFiles::bytes(content));
        }

        return std::make_unique<MemoryPackage>("memory", std::move(contents), "https://example.com/apps/memory");
    }

    // Returns the bytes of a zip archive with the files, built by libzip in the temporary directory.
    std::vector<std::uint8_t> makeZip(const std::map<std::string, std::string>& files) {
        const std::filesystem::path path = directory.getPath() / "archive.zip";
        std::vector<test::ZipArchives::Entry> entries;
        for (const auto& [name, content] : files) {
            entries.push_back({.name = name, .bytes = test::TestFiles::bytes(content)});
        }

        test::ZipArchives::write(path, entries);
        std::vector<std::uint8_t> data = test::TestFiles::read(path);
        if (!std::filesystem::remove(path)) {
            throw std::runtime_error("The test could not remove the zip archive it read.");
        }

        return data;
    }

    [[nodiscard]] static std::string getError(const std::function<void()>& action) {
        try {
            action();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    test::TemporaryDirectory directory;
};

TEST_P(PackageTest, ReadsFilesAndAssets) {
    const std::unique_ptr<Package> package = makePackage();
    EXPECT_FALSE(package->getName().empty());
    EXPECT_TRUE(package->exists("source/main.lua"));
    EXPECT_TRUE(package->exists("./source/main.lua"));
    EXPECT_FALSE(package->exists("source/missing.lua"));
    EXPECT_EQ(package->readText("source/main.lua"), "print('hi')");
    EXPECT_TRUE(package->assetExists("maps/island.tmj"));
    EXPECT_EQ(package->readAssetText("maps/island.tmj"), "{\"width\": 2}");
    EXPECT_EQ(package->readAsset("audio/hit.ogg").size(), 4U);
    EXPECT_THROW(static_cast<void>(package->read("missing.lua")), std::runtime_error);
    EXPECT_THROW(static_cast<void>(package->read("../outside")), std::invalid_argument);
}

TEST_P(PackageTest, ReadsFilesInRanges) {
    const std::unique_ptr<Package> package = makePackage();
    EXPECT_EQ(package->getFileSize("source/main.lua"), 11U);
    EXPECT_EQ(package->getAssetSize("maps/island.tmj"), 12U);
    EXPECT_THROW(static_cast<void>(package->getFileSize("source/missing.lua")), std::runtime_error);
    EXPECT_EQ(package->readRange("source/main.lua", 6, 4), test::TestFiles::bytes("'hi'"));
    EXPECT_EQ(package->readRange("source/main.lua", 6, 100), test::TestFiles::bytes("'hi')"));
    EXPECT_TRUE(package->readRange("source/main.lua", 50, 4).empty());
    EXPECT_EQ(package->readAssetRange("maps/island.tmj", 2, 5), test::TestFiles::bytes("width"));

    // A reader moves back and forth through its file.
    const std::unique_ptr<PackageReader> reader = package->openReader("content/maps/island.tmj");
    EXPECT_EQ(reader->getSize(), 12U);
    std::vector<std::uint8_t> bytes(3);
    reader->readExactly(9, bytes);
    EXPECT_EQ(bytes, test::TestFiles::bytes(" 2}"));
    reader->readExactly(1, bytes);
    EXPECT_EQ(bytes, test::TestFiles::bytes("\"wi"));
    EXPECT_EQ(reader->read(12, bytes), 0U);
    EXPECT_THROW(reader->readExactly(11, bytes), std::runtime_error);
    EXPECT_THROW(static_cast<void>(package->openReader("missing.lua")), std::runtime_error);

    // Every package names a missing file by its path inside the package, never by a path of the host.
    const std::string missing = "The package file \"" + std::string(package->getName()) + "/source/missing.lua\" was not found.";
    EXPECT_EQ(getError([&] { static_cast<void>(package->getFileSize("source/missing.lua")); }), missing);
    EXPECT_EQ(getError([&] { static_cast<void>(package->openReader("./source/missing.lua")); }), missing);
}

TEST_P(PackageTest, CarriesThePluginsOfTheApp) {
    const std::unique_ptr<Package> package = makePackage();
    EXPECT_EQ(haylen::core::AppConfig::fromPackage(*package).plugins.at("ads").parameters.at("testMode"), true);
    EXPECT_EQ(package->list(Path::kPluginsDirectory), (std::vector<std::string>{"plugins/ads/plugin.json", "plugins/ads/source/init.lua"}));
    EXPECT_EQ(package->readText(Path::plugin("ads", "source/init.lua")), "return {}");
    EXPECT_EQ(package->listAssets("").size(), 2U) << "The files of plugins are no assets.";
}

TEST_P(PackageTest, ListsFilesRecursively) {
    const std::unique_ptr<Package> package = makePackage();
    EXPECT_EQ(package->list("content"), (std::vector<std::string>{"content/audio/hit.ogg", "content/maps/island.tmj"}));
    EXPECT_EQ(package->listAssets(""), (std::vector<std::string>{"audio/hit.ogg", "maps/island.tmj"}));
    EXPECT_EQ(package->listAssets("maps"), (std::vector<std::string>{"maps/island.tmj"}));
    EXPECT_TRUE(package->list("nothing").empty());

    // A folder that climbs out of `content` is rejected like any asset path, instead of listing the whole package.
    EXPECT_THROW(static_cast<void>(package->listAssets("..")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(package->listAssets("maps/../..")), std::invalid_argument);
}

INSTANTIATE_TEST_SUITE_P(Sources, PackageTest, ::testing::Values("directory", "zipFile", "zipMemory", "memory"), PackageTest::nameSource);

TEST(PackageOpenTest, RejectsMissingAndInvalidPackages) {
    test::TemporaryDirectory directory;
    EXPECT_THROW(static_cast<void>(Package::openDirectory(directory.getPath() / "missing")), std::runtime_error);
    EXPECT_THROW(static_cast<void>(Package::open(directory.getPath() / "missing.zip")), std::runtime_error);
    EXPECT_THROW(static_cast<void>(Package::openZip(test::TestFiles::bytes("not a zip"), "broken.zip")), std::runtime_error);

    directory.write("broken.zip", "not a zip");
    try {
        static_cast<void>(Package::open(directory.getPath() / "broken.zip"));
        ADD_FAILURE() << "A file that is no zip archive must be rejected.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The package archive \"broken.zip\" is damaged or is not a zip file. Make it again, such as with \"haylen app zip\".");
    }

    // The name of a downloaded file says little, so the sentence tells the address it came from.
    try {
        static_cast<void>(Package::open(directory.getPath() / "broken.zip", "https://example.com/apps/garden.zip?token=secret"));
        ADD_FAILURE() << "A downloaded file that is no zip archive must be rejected.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The package archive \"broken.zip\" from \"https://example.com/apps/garden.zip\" is damaged or is not a zip file. Make it again, such as with \"haylen app zip\".");
    }
}

// The paths of a package are normalized, so an entry whose name is not one could be listed and never read.
TEST(PackageOpenTest, RefusesZipEntriesWhoseNamesAreNotNormalized) {
    test::TemporaryDirectory directory;
    for (const char* entryName : {"./haylen.json", "content\\hero.png", "/haylen.json", "../haylen.json", "content//hero.png"}) {
        const std::string name = entryName;
        const std::filesystem::path file = directory.getPath() / "app.zip";
        test::ZipArchives::write(file, {{.name = "source/main.lua", .bytes = test::TestFiles::bytes("{}")}, {.name = name, .bytes = test::TestFiles::bytes("{}")}});

        try {
            static_cast<void>(Package::open(file));
            ADD_FAILURE() << "The entry \"" << name << "\" must be refused.";
        } catch (const std::runtime_error& failure) {
            EXPECT_EQ(std::string(failure.what()), "The package archive \"app.zip\" holds the entry \"" + name + "\", whose name is not a relative path with forward slashes, such as \"content/images/hero.png\". Make the archive with \"haylen app zip\".");
        }
    }
}

TEST(PackageOpenTest, ReportsDamagedZipEntries) {
    test::TemporaryDirectory directory;
    const std::filesystem::path file = directory.getPath() / "app.zip";
    test::ZipArchives::write(file, {{.name = "content/level.txt", .bytes = std::vector<std::uint8_t>(64 * 1024, 'a'), .deflate = true}});

    // The compressed bytes of the only entry follow its local header of 30 bytes, its name and its extra field, and a first byte with every bit set starts a deflate block of a type that does not exist.
    std::vector<std::uint8_t> bytes = test::TestFiles::read(file);
    ASSERT_GT(bytes.size(), 30U);
    ASSERT_EQ(bytes[8], ZIP_CM_DEFLATE);
    const std::size_t nameLength = std::size_t{bytes[26]} | std::size_t{bytes[27]} << 8;
    const std::size_t extraLength = std::size_t{bytes[28]} | std::size_t{bytes[29]} << 8;
    bytes[30 + nameLength + extraLength] = 0xFF;
    const std::unique_ptr<Package> package = Package::openZip(std::move(bytes), "broken.zip");

    // Reading from the start and skipping forward to a later offset both stop at the damage instead of returning bytes the entry does not hold.
    const std::string message = "The package file \"broken.zip/content/level.txt\" could not be read.";
    for (const std::uint64_t offset : {std::uint64_t{0}, std::uint64_t{1000}}) {
        try {
            static_cast<void>(package->readRange("content/level.txt", offset, 100));
            ADD_FAILURE() << "A damaged entry must fail at " << offset << ".";
        } catch (const std::runtime_error& failure) {
            EXPECT_EQ(std::string(failure.what()), message);
        }
    }
}

// One changed byte of a level or a script reads without an error unless the reader compares the checksum of the archive.
TEST(PackageOpenTest, RefusesAZipEntryWhoseBytesChanged) {
    test::TemporaryDirectory directory;
    const std::filesystem::path file = directory.getPath() / "app.zip";
    const std::vector<std::uint8_t> level = test::TestFiles::randomBytes(1000, 3);
    test::ZipArchives::write(file, {{.name = "content/level.bin", .bytes = level}, {.name = "content/plain.txt", .bytes = test::TestFiles::bytes("Plain text stays readable.")}});

    std::vector<std::uint8_t> bytes = test::TestFiles::read(file);
    const auto held = std::ranges::search(bytes, std::span(level).subspan(100, 100));
    ASSERT_FALSE(held.empty()) << "The archive holds bytes that do not compress as they are.";
    held.front() ^= 1U;

    const std::unique_ptr<Package> package = Package::openZip(std::move(bytes), "changed.zip");
    try {
        static_cast<void>(package->readAsset("level.bin"));
        ADD_FAILURE() << "An entry whose bytes changed must fail.";
    } catch (const std::runtime_error& failure) {
        EXPECT_EQ(std::string(failure.what()), "The package file \"changed.zip/content/level.bin\" could not be read.");
    }

    EXPECT_EQ(package->readAssetText("plain.txt"), "Plain text stays readable.");
}

// A whole read takes the memory of the size that the archive gives, so an archive of a few bytes must not name a gigabyte.
TEST(PackageOpenTest, RefusesAZipEntryThatClaimsMoreBytesThanItHolds) {
    test::TemporaryDirectory directory;
    const std::filesystem::path file = directory.getPath() / "app.zip";
    test::ZipArchives::write(file, {{.name = "content/level.txt", .bytes = std::vector<std::uint8_t>(4096, 'a'), .deflate = true}});

    // The record of the entry in the central directory starts with its signature and gives the size at its byte 24.
    std::vector<std::uint8_t> bytes = test::TestFiles::read(file);
    constexpr std::array<std::uint8_t, 4> kRecord{'P', 'K', 1, 2};
    const auto record = std::ranges::search(bytes, kRecord);
    ASSERT_GT(bytes.end() - record.begin(), 28);
    constexpr std::array<std::uint8_t, 4> kGigabyte{0, 0, 0, 0x40};
    std::ranges::copy(kGigabyte, record.begin() + 24);

    const std::unique_ptr<Package> package = Package::openZip(std::move(bytes), "huge.zip");
    const test::AllocationTracker tracker;
    try {
        static_cast<void>(package->readAsset("level.txt"));
        ADD_FAILURE() << "An entry that claims a gigabyte must fail.";
    } catch (const std::runtime_error& failure) {
        EXPECT_EQ(std::string(failure.what()), "The package file \"huge.zip/content/level.txt\" is damaged, since the archive gives it a size that its bytes never reach. Make the archive again, such as with \"haylen app zip\".");
    }

    EXPECT_LT(tracker.getLargest(), std::size_t{1} << 20);
}

TEST(PackageOpenTest, ReportsAFolderFileThatShrinksWhileItIsRead) {
    test::TemporaryDirectory directory;
    directory.write("content/level.bin", std::string(1000, 'a'));
    const std::unique_ptr<Package> package = Package::open(directory.getPath());
    const std::unique_ptr<PackageReader> reader = package->openReader("content/level.bin");

    // A reader keeps the size its file had when it opened, so a file that loses bytes fails the read instead of handing out less.
    std::filesystem::resize_file(directory.getPath() / "content" / "level.bin", 10);
    std::vector<std::uint8_t> bytes(100);
    try {
        static_cast<void>(reader->read(0, bytes));
        ADD_FAILURE() << "A file that shrank must fail the read.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), "The package file \"" + std::string(package->getName()) + "/content/level.bin\" could not be read.");
    }
}

TEST(PackageOpenTest, OpensZipFilesWithoutReadingThemWhole) {
    test::TemporaryDirectory directory;
    const std::vector<std::uint8_t> large = test::TestFiles::randomBytes(8 * 1024 * 1024, 1);
    test::ZipArchives::write(directory.getPath() / "app.zip", {{.name = "content/large.bin", .bytes = large}, {.name = "content/small.json", .bytes = test::TestFiles::bytes("{}")}});

    std::unique_ptr<Package> package;
    {
        const test::AllocationTracker tracker;
        package = Package::open(directory.getPath() / "app.zip");
        EXPECT_EQ(package->readAssetText("small.json"), "{}");
        EXPECT_LT(tracker.getLargest(), std::size_t{1} << 20) << "Opening an archive and reading a small entry never holds the whole archive.";
    }

    // A compressed entry reads ranges forward and backward.
    const std::vector<std::uint8_t> late = package->readAssetRange("large.bin", 6 * 1024 * 1024, 1000);
    const std::vector<std::uint8_t> early = package->readAssetRange("large.bin", 1000, 1000);
    EXPECT_TRUE(std::equal(late.begin(), late.end(), large.begin() + 6 * 1024 * 1024));
    EXPECT_TRUE(std::equal(early.begin(), early.end(), large.begin() + 1000));
    EXPECT_EQ(package->readAsset("large.bin"), large);
}

TEST(PackageOpenTest, KeepsAZipReaderSafeWhenItsArchiveShrinks) {
    test::TemporaryDirectory directory;
    const std::filesystem::path file = directory.getPath() / "app.zip";
    const std::vector<std::uint8_t> large = test::TestFiles::randomBytes(4 * 1024 * 1024, 2);
    test::ZipArchives::write(file, {{.name = "content/large.bin", .bytes = large}});

    const std::unique_ptr<Package> package = Package::open(file);
    std::unique_ptr<PackageReader> reader = package->openReader("content/large.bin");
    std::vector<std::uint8_t> bytes(1000);
    reader->readExactly(2 * 1024 * 1024, bytes);

    // Going back in a compressed entry opens it again, which fails once the archive lost its bytes, and the reader still reads and closes safely.
    std::filesystem::resize_file(file, 0);
    EXPECT_THROW(reader->readExactly(0, bytes), std::runtime_error);
    EXPECT_THROW(reader->readExactly(0, bytes), std::runtime_error);
    reader.reset();
}

#if !defined(_WIN32)
TEST(PackageOpenTest, RefusesToListAFolderPartly) {
    test::TemporaryDirectory directory;
    directory.write("content/maps/island.tmj", "{}");
    directory.write("content/locked/secret.json", "{}");
    const std::filesystem::path locked = directory.getPath() / "content" / "locked";
    std::filesystem::permissions(locked, std::filesystem::perms::none);

    // A user who reads every folder, such as the superuser, cannot meet the problem.
    std::error_code denied;
    const std::filesystem::directory_iterator probe(locked, denied);

    if (!denied) {
        std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
        GTEST_SKIP() << "The user reads folders without permission.";
    }

    const std::unique_ptr<Package> package = Package::open(directory.getPath());
    std::string message;
    try {
        static_cast<void>(package->listAssets(""));
    } catch (const std::runtime_error& error) {
        message = error.what();
    }

    std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
    EXPECT_TRUE(message.starts_with("The package folder \"" + std::string(package->getName()) + "/content\" could not be listed")) << message;
    EXPECT_EQ(message.find(directory.getPath().generic_string()), std::string::npos) << "The message names the folder inside the package.";
}

TEST(PackageOpenTest, ReportsAFolderFileItCannotOpen) {
    test::TemporaryDirectory directory;
    directory.write("content/secret.json", "{}");
    const std::filesystem::path locked = directory.getPath() / "content" / "secret.json";
    std::filesystem::permissions(locked, std::filesystem::perms::none);

    if (std::ifstream(locked).is_open()) {
        std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
        GTEST_SKIP() << "The user reads files without permission.";
    }

    const std::unique_ptr<Package> package = Package::open(directory.getPath());
    std::string message;
    try {
        static_cast<void>(package->readAsset("secret.json"));
    } catch (const std::runtime_error& error) {
        message = error.what();
    }

    std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
    EXPECT_EQ(message, "The package file \"" + std::string(package->getName()) + "/content/secret.json\" could not be opened.");
}

TEST(PackageOpenTest, TellsAnArchiveItMayNotReadFromADamagedOne) {
    test::TemporaryDirectory directory;
    directory.write("app.zip", "not a zip");
    const std::filesystem::path locked = directory.getPath() / "app.zip";
    std::filesystem::permissions(locked, std::filesystem::perms::none);

    if (std::ifstream(locked).is_open()) {
        std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
        GTEST_SKIP() << "The user reads files without permission.";
    }

    std::string message;
    try {
        static_cast<void>(Package::open(locked));
    } catch (const std::runtime_error& error) {
        message = error.what();
    }

    std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
    EXPECT_EQ(message, "The package archive \"app.zip\" could not be read. Check that the app may read the file.");
}
#endif

TEST(CompositePackageTest, ShowsLaterLayersOverEarlierOnes) {
    const auto base = std::make_shared<MemoryPackage>("base", std::map<std::string, std::vector<std::uint8_t>>{{"content/a.txt", test::TestFiles::bytes("base a")}, {"content/b.txt", test::TestFiles::bytes("base b")}});
    const auto patch = std::make_shared<MemoryPackage>("patch", std::map<std::string, std::vector<std::uint8_t>>{{"content/b.txt", test::TestFiles::bytes("patched b")}, {"content/c.txt", test::TestFiles::bytes("patch c")}});
    const CompositePackage package("app", {base, patch});

    EXPECT_EQ(package.getName(), "app");
    EXPECT_EQ(package.readAssetText("a.txt"), "base a");
    EXPECT_EQ(package.readAssetText("b.txt"), "patched b");
    EXPECT_EQ(package.getAssetSize("b.txt"), 9U);
    EXPECT_EQ(package.readAssetText("c.txt"), "patch c");
    EXPECT_EQ(package.listAssets(""), (std::vector<std::string>{"a.txt", "b.txt", "c.txt"}));
    EXPECT_FALSE(package.exists("content/d.txt"));
    EXPECT_THROW(static_cast<void>(package.read("content/d.txt")), std::runtime_error);
}

TEST(MemoryPackageTest, ReadsTheContentOfTheListedPluginsOnly) {
    MemoryPackage package("ocean");
    package.setFile("content/boat.png", test::TestFiles::bytes("boat"));
    package.setFile("plugins/ocean-kit/plugin.json", test::TestFiles::bytes("{}"));
    package.setFile("plugins/ocean-kit/content/models/buoy.glb", test::TestFiles::bytes("buoy"));
    package.setFile("plugins/sky-kit/content/clouds.png", test::TestFiles::bytes("clouds"));
    EXPECT_EQ(package.readAssetText("@ocean-kit/models/buoy.glb"), "buoy");
    EXPECT_EQ(package.listAssets("@ocean-kit"), std::vector<std::string>{"@ocean-kit/models/buoy.glb"});
    EXPECT_EQ(package.listAssets(""), std::vector<std::string>{"boat.png"});

    try {
        static_cast<void>(package.readAsset("@sky-kit/clouds.png"));
        FAIL() << "The content of a plugin that the app does not list stays out of reach.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The asset \"@sky-kit/clouds.png\" is in the content of the plugin \"sky-kit\", which the app does not list. Add the plugin to \"plugins\" of \"haylen.json\".");
    }
}

TEST(MemoryPackageTest, ReplacesAndRemovesFiles) {
    MemoryPackage package("editor");
    package.setFile("main.lua", test::TestFiles::bytes("a"));
    EXPECT_EQ(package.readText("main.lua"), "a");
    const std::unique_ptr<PackageReader> reader = package.openReader("main.lua");
    package.setFile("./main.lua", test::TestFiles::bytes("b"));
    EXPECT_EQ(package.readText("main.lua"), "b");
    std::vector<std::uint8_t> opened(1);
    reader->readExactly(0, opened);
    EXPECT_EQ(opened, test::TestFiles::bytes("a")) << "A reader keeps the bytes its file had when it opened.";
    EXPECT_TRUE(package.removeFile("main.lua"));
    EXPECT_FALSE(package.removeFile("main.lua"));
    EXPECT_FALSE(package.exists("main.lua"));
}

TEST(OverlayPackageTest, ReadsReplacedFilesOverTheBaseAndHidesRemovedOnes) {
    const auto base = std::make_shared<MemoryPackage>("base", std::map<std::string, std::vector<std::uint8_t>>{{"source/a.lua", test::TestFiles::bytes("a")}, {"source/b.lua", test::TestFiles::bytes("b")}, {"content/c.json", test::TestFiles::bytes("{}")}});
    EXPECT_THROW(static_cast<void>(OverlayPackage(nullptr)), std::invalid_argument);
    OverlayPackage overlay(base);
    overlay.setFile("source/a.lua", test::TestFiles::bytes("edited"));
    EXPECT_TRUE(overlay.removeFile("source/b.lua"));
    EXPECT_FALSE(overlay.removeFile("source/missing.lua"));
    overlay.setFile("./source//d.lua", test::TestFiles::bytes("added"));
    overlay.setFile("content/e.json", test::TestFiles::bytes("[]"));

    EXPECT_EQ(overlay.readText("source/a.lua"), "edited");
    EXPECT_EQ(overlay.getFileSize("source/a.lua"), 6U);
    EXPECT_FALSE(overlay.exists("source/b.lua"));
    EXPECT_THROW(static_cast<void>(overlay.read("source/b.lua")), std::runtime_error);
    EXPECT_EQ(overlay.readText("source/d.lua"), "added");
    EXPECT_EQ(overlay.readAssetText("c.json"), "{}");
    EXPECT_EQ(overlay.list("source"), (std::vector<std::string>{"source/a.lua", "source/d.lua"}));
    EXPECT_EQ(overlay.list("content"), (std::vector<std::string>{"content/c.json", "content/e.json"}));
    EXPECT_EQ(overlay.getName(), "base");
    EXPECT_FALSE(overlay.isModuleBytecode("source/a.lua"));
    EXPECT_EQ(base->readText("source/a.lua"), "a");

    overlay.setFile("source/b.lua", test::TestFiles::bytes("back"));
    EXPECT_EQ(overlay.readText("source/b.lua"), "back");
    EXPECT_THROW(overlay.setFile("../secret.lua", {}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(overlay.exists("/etc/passwd")), std::invalid_argument);
}

} // namespace haylen::io
