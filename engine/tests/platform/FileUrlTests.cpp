#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>

#include "platform/FileUrl.hpp"

namespace haylen::platform {

class FileUrlTest : public ::testing::Test {};

TEST_F(FileUrlTest, ReadsThePathsOfTheFileUrlsOfEverySystem) {
    EXPECT_EQ(FileUrl::toPath("file:///Users/ana/Levels/My%20Level.level"), "/Users/ana/Levels/My Level.level");
    EXPECT_EQ(FileUrl::toPath("file://localhost/home/ana/a.level"), "/home/ana/a.level");
    EXPECT_EQ(FileUrl::toPath("FILE:///C:/Levels/Ilha%C3%A9.level"), "C:/Levels/Ilha\xC3\xA9.level");
    EXPECT_EQ(FileUrl::toPath("file://server/share/a.level"), "//server/share/a.level");
    EXPECT_EQ(FileUrl::toPath("file:///data/a.level?version=2#top"), "/data/a.level");
}

TEST_F(FileUrlTest, LeavesEveryOtherUrlToTheLinks) {
    EXPECT_EQ(FileUrl::toPath("island://open?map=harbor"), std::nullopt);
    EXPECT_EQ(FileUrl::toPath("https://example.com/a.level"), std::nullopt);
    EXPECT_EQ(FileUrl::toPath("file:"), std::nullopt);
    EXPECT_EQ(FileUrl::toPath("file://server"), std::nullopt);
    EXPECT_EQ(FileUrl::toPath("file:///a%2"), std::nullopt);
    EXPECT_EQ(FileUrl::toPath("file:///a%zz"), std::nullopt);
}

TEST_F(FileUrlTest, WritesThePathOfAFileAsAUrlThatReadsBack) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / std::filesystem::path(u8"Ilha é #1.level");
    const std::string url = FileUrl::fromPath(path);
    EXPECT_TRUE(url.starts_with("file:///"));
    EXPECT_EQ(url.find(' '), std::string::npos);
    EXPECT_EQ(url.find('#'), std::string::npos);

    const std::optional<std::string> read = FileUrl::toPath(url);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(std::filesystem::path(std::u8string(read->begin(), read->end())), std::filesystem::absolute(path));
}

} // namespace haylen::platform
