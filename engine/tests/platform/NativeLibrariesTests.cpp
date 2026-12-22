#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include "haylen/platform/native/NativeLibraries.hpp"
#include "support/TestPaths.hpp"

namespace haylen::platform {

class NativeLibrariesTest : public ::testing::Test {
  protected:
    // Whether a place that the message lists lies in the folder. The places name the real folder of the executable, which a path through a symbolic link, such as one of the build tree, names in another way, so the folders compare as the same folder on disk.
    [[nodiscard]] static bool listsPlaceIn(const std::string& message, const std::filesystem::path& folder) {
        std::istringstream lines(message);
        std::string line;
        while (std::getline(lines, line)) {
            const std::size_t end = line.rfind(": ");
            if (!line.starts_with("  ") || end == std::string::npos) {
                continue;
            }

            std::error_code error;
            const std::filesystem::path place(line.substr(2, end - 2));
            if (std::filesystem::equivalent(place.parent_path(), folder, error)) {
                return true;
            }
        }

        return false;
    }

    static int linkedTwice(int value) {
        return value * 2;
    }

    NativeLibraries libraries;
};

TEST_F(NativeLibrariesTest, NamesTheFilesOfALibraryOnThePlatform) {
    EXPECT_EQ(NativeLibraries::getFileNames("game_platform.dll"), (std::vector<std::string>{"game_platform.dll"}));
    EXPECT_EQ(NativeLibraries::getFileNames("libgame_platform.so.1"), (std::vector<std::string>{"libgame_platform.so.1"}));
#if defined(_WIN32)
    EXPECT_EQ(NativeLibraries::getFileNames("native-test"), (std::vector<std::string>{"native-test.dll"}));
#elif defined(__APPLE__)
    EXPECT_EQ(NativeLibraries::getFileNames("native-test"), (std::vector<std::string>{"libnative-test.dylib", "native-test.framework/native-test"}));
#else
    EXPECT_EQ(NativeLibraries::getFileNames("native-test"), (std::vector<std::string>{"libnative-test.so"}));
#endif
    EXPECT_TRUE(NativeLibraries::isAvailable());
}

TEST_F(NativeLibrariesTest, LoadsByPathAndByNameNextToTheExecutable) {
    const NativeLibraries::Library byPath = libraries.open(test::TestPaths::getNativeTestLibrary().string());
    ASSERT_NE(byPath.handle, nullptr);
    EXPECT_FALSE(byPath.linked);
    auto* add = reinterpret_cast<std::int32_t (*)(std::int32_t, std::int32_t)>(libraries.findSymbol(byPath, "native_test_add"));
    ASSERT_NE(add, nullptr);
    EXPECT_EQ(add(20, 22), 42);
    EXPECT_EQ(libraries.findSymbol(byPath, "native_test_missing"), nullptr);

    // The tests run next to the library, which is where a packaged app keeps its libraries on desktop platforms.
    const NativeLibraries::Library byName = libraries.open("native-test");
    EXPECT_EQ(byName.handle, byPath.handle);
    EXPECT_EQ(std::filesystem::path(byName.path).filename(), test::TestPaths::getNativeTestLibrary().filename());
    EXPECT_EQ(libraries.findSymbol("native_test_add"), reinterpret_cast<void*>(add));
    EXPECT_EQ(libraries.findSymbol("native_test_nowhere"), nullptr);
}

// A library stays loaded for the rest of its process, so the copy of the test library lives in a folder of the build tree instead of a temporary folder, which a loaded library would keep on Windows.
TEST_F(NativeLibrariesTest, SearchesAddedFoldersBeforeThePlatformFolders) {
    const std::filesystem::path folder = test::TestPaths::getNativeSearchFolder();
    const std::filesystem::path library = test::TestPaths::getNativeTestLibrary();
    const std::vector<std::string> names = NativeLibraries::getFileNames("native-copy");
    ASSERT_FALSE(names.empty());
    std::filesystem::create_directories(folder);
    std::filesystem::copy_file(library, folder / names.front(), std::filesystem::copy_options::update_existing);

    EXPECT_THROW(static_cast<void>(libraries.open("native-copy")), std::runtime_error);
    libraries.addSearchFolder(folder);
    const NativeLibraries::Library loaded = libraries.open("native-copy");
    EXPECT_NE(loaded.handle, nullptr);
    EXPECT_NE(libraries.findSymbol(loaded, "native_test_checksum"), nullptr);
}

TEST_F(NativeLibrariesTest, ListsEveryPlaceItSearched) {
    try {
        static_cast<void>(libraries.open("native_nowhere"));
        FAIL() << "A missing library loads.";
    } catch (const std::runtime_error& error) {
        const std::string message = error.what();
        EXPECT_NE(message.find("The native library \"native_nowhere\" could not be loaded. These are the places it searched:"), std::string::npos);
        EXPECT_TRUE(listsPlaceIn(message, test::TestPaths::getNativeTestLibrary().parent_path())) << message;
        EXPECT_NE(message.find("not found"), std::string::npos);
        EXPECT_NE(message.find("The libraries linked into the app: none of this name"), std::string::npos);
    }

    try {
        static_cast<void>(libraries.open("/nowhere/libnative_nowhere.so"));
        FAIL() << "A missing path loads.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("/nowhere/libnative_nowhere.so: not found"), std::string::npos);
        EXPECT_EQ(std::string(error.what()).find("linked into the app"), std::string::npos);
    }

    EXPECT_THROW(static_cast<void>(libraries.open("")), std::invalid_argument);
}

TEST_F(NativeLibrariesTest, FindsTheSymbolsOfLinkedLibraries) {
    libraries.addLinked("native_linked", {{"native_linked_twice", reinterpret_cast<void*>(&linkedTwice)}});
    const NativeLibraries::Library linked = libraries.open("native_linked");
    EXPECT_TRUE(linked.linked);
    EXPECT_EQ(linked.handle, nullptr);
    EXPECT_EQ(libraries.findSymbol(linked, "native_linked_twice"), reinterpret_cast<void*>(&linkedTwice));
    EXPECT_EQ(libraries.findSymbol(linked, "native_linked_other"), nullptr);
    EXPECT_EQ(libraries.findSymbol("native_linked_twice"), reinterpret_cast<void*>(&linkedTwice));

    libraries.addLinked("native_unknown", {});
    EXPECT_EQ(libraries.findSymbol(libraries.open("native_unknown"), "native_linked_twice"), nullptr);
}

} // namespace haylen::platform
