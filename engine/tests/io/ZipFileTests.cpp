#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <variant>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/io/ZipFile.hpp"
#include "support/SchedulerPump.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/ZipArchives.hpp"

namespace haylen::io {

class ZipFileTest : public ::testing::Test {
  protected:
    // Returns the sentence that a refused call throws.
    template <typename Failure, typename Call> [[nodiscard]] static std::string reasonOf(const Call& call) {
        try {
            call();
        } catch (const Failure& failure) {
            return failure.what();
        }

        return "The call did not fail.";
    }

    test::TemporaryDirectory directory;
    const std::filesystem::path& root = directory.getPath();
};

TEST_F(ZipFileTest, ExtractsWhatItWroteOverTheFilesOfTheFolder) {
    directory.write("harbor.json", R"({"name": "Harbor"})");
    directory.write("maps/maps/harbor.json", "old");
    directory.write("maps/notes.txt", "kept");
    const std::filesystem::path file = root / u8"baía.zip";
    ZipFile::create(file, {{.file = root / "harbor.json", .name = "maps/harbor.json"}, {.file = root / "maps" / "notes.txt", .name = "credits.txt"}});

    const std::vector<ZipFile::Entry> entries = ZipFile::list(file);
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].name, "maps/harbor.json");
    EXPECT_EQ(entries[0].size, 18U);
    EXPECT_TRUE(entries[0].safe);

    ZipFile::extract(file, root / "maps");
    EXPECT_EQ(test::TestFiles::readText(root / "maps/maps/harbor.json"), R"({"name": "Harbor"})");
    EXPECT_EQ(test::TestFiles::readText(root / "maps/credits.txt"), "kept");
    EXPECT_EQ(test::TestFiles::readText(root / "maps/notes.txt"), "kept");
}

TEST_F(ZipFileTest, WritesNothingOutsideTheFolderAndNamesTheFileThatFailed) {
    test::ZipArchives::write(root / "evil.zip", {{.name = "good.txt", .bytes = test::TestFiles::bytes("good")}, {.name = "../evil.txt", .bytes = test::TestFiles::bytes("evil")}});
    const std::vector<ZipFile::Entry> entries = ZipFile::list(root / "evil.zip");
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_TRUE(entries[0].safe);
    EXPECT_FALSE(entries[1].safe);

    const std::string refused = reasonOf<std::runtime_error>([this] { ZipFile::extract(root / "evil.zip", root / "out"); });
    EXPECT_NE(refused.find("evil.zip\" could not be extracted. The entry \"../evil.txt\" would leave the destination folder."), std::string::npos) << refused;
    EXPECT_FALSE(std::filesystem::exists(root / "evil.txt"));
    EXPECT_FALSE(std::filesystem::exists(root / "out"));

    directory.write("text.zip", "This is no zip file.");
    EXPECT_NE(reasonOf<std::runtime_error>([this] { static_cast<void>(ZipFile::list(root / "text.zip")); }).find("text.zip\" could not be read."), std::string::npos);
}

TEST_F(ZipFileTest, KeepsTheOldFileWhenItCannotWriteTheNewOne) {
    directory.write("backup.zip", "old");
    EXPECT_NE(reasonOf<std::invalid_argument>([this] { ZipFile::create(root / "backup.zip", {{.file = root / "backup.zip", .name = "../save.json"}}); }).find("The name \"../save.json\""), std::string::npos);
    EXPECT_NE(reasonOf<std::runtime_error>([this] { ZipFile::create(root / "backup.zip", {{.file = root / "missing.json", .name = "save.json"}}); }).find("missing.json\" does not exist."), std::string::npos);
    EXPECT_EQ(test::TestFiles::readText(root / "backup.zip"), "old");
}

TEST_F(ZipFileTest, AnswersOnTheFrameThreadUnlessTheOwnerEnded) {
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    directory.write("save.json", "{}");
    const std::thread::id frameThread = std::this_thread::get_id();
    std::optional<std::string> failure;
    std::vector<ZipFile::Entry> entries;

    // clang-format off
    std::ignore = ZipFile::createAsync(jobs, root / "backup.zip", {{.file = root / "save.json", .name = "save.json"}}, [this, &jobs, &entries, frameThread](const core::JobSystem::Result<std::monostate>& written) {
        ASSERT_TRUE(written.isOk()) << written.error;
        EXPECT_EQ(std::this_thread::get_id(), frameThread);
        std::ignore = ZipFile::listAsync(jobs, root / "backup.zip", [&entries](core::JobSystem::Result<std::vector<ZipFile::Entry>> listed) {
            ASSERT_TRUE(listed.isOk()) << listed.error;
            entries = std::move(*listed.value);
        });
    });
    std::ignore = ZipFile::extractAsync(jobs, root / "missing.zip", root / "out", [&failure](const core::JobSystem::Result<std::monostate>& extracted) { failure = extracted.error; });
    // clang-format on

    core::LifetimeSource gone;
    std::ignore = ZipFile::listAsync(jobs, root / "backup.zip", [](const core::JobSystem::Result<std::vector<ZipFile::Entry>>&) { ADD_FAILURE() << "An owner that ended got an answer."; }, gone.getLifetime());
    gone.end();

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&failure, &entries] { return failure.has_value() && !entries.empty(); }));
    EXPECT_EQ(entries.front().name, "save.json");
    EXPECT_NE(failure->find("missing.zip\" could not be extracted."), std::string::npos) << *failure;
}

} // namespace haylen::io
