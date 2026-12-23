#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

#include "haylen/core/Engine.hpp"
#include "haylen/storage/SharedContainerClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// The apps of an app group share the files of the group, which every app reaches only for the groups that `storage.appGroups` of its `haylen.json` lists.
class SharedStorageTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kGroup = "group.com.haylen.app.notes";

    [[nodiscard]] StoragePlugin& getPlugin() {
        return fixture.engine().getService<StoragePlugin>();
    }

    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Haylen Notes", "identifier": "com.haylen.app.notes", "storage": {"appGroups": ["group.com.haylen.app.notes"]}})"}}, std::make_unique<test::TestApplication>(nullptr)};
};

TEST_F(SharedStorageTest, AnotherAppOfTheGroupReadsWhatTheAppWrote) {
    fixture.frames(1);
    getPlugin().getSharedStorage(kGroup).writeText("today.txt", "Buy bread.");
    EXPECT_FALSE(fixture.engine().getStorage().exists("today.txt"));

    fixture.launch({{"haylen.json", R"({"name": "Haylen Widget", "identifier": "com.haylen.app.widget", "storage": {"appGroups": ["group.com.haylen.app.notes"]}})"}});
    fixture.frames(1);
    EXPECT_EQ(getPlugin().getSharedStorage(kGroup).readText("today.txt"), "Buy bread.");
    EXPECT_FALSE(fixture.engine().getStorage().exists("today.txt"));
}

TEST_F(SharedStorageTest, KeepsTheFilesInTheFolderThatThePlatformAnswers) {
    fixture.frames(1);
    const std::filesystem::path folder(fixture.engine().getClient<SharedContainerClient>().getFolder(kGroup));
    EXPECT_EQ(getPlugin().getSharedStorage(kGroup).getRoot(), folder);
    EXPECT_TRUE(folder.generic_string().ends_with("app-groups/group.com.haylen.app.notes")) << folder;
}

TEST_F(SharedStorageTest, RefusesAGroupThatTheManifestLeavesOut) {
    fixture.frames(1);
    try {
        std::ignore = getPlugin().getSharedStorage("group.com.haylen.app.other");
        FAIL() << "The storage opened a group that \"storage.appGroups\" leaves out.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The app group \"group.com.haylen.app.other\" is not in \"storage.appGroups\" of \"haylen.json\". Add it there, so every platform gives the app its folder.");
    }
}

} // namespace haylen::storage
