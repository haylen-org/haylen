#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

// The paths file next to the program names the files of the tree that built it, which the program reads at run time, and a program without the file or with a damaged one says so and keeps the paths it read.
class TestPathsTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string refusal(const std::filesystem::path& program) {
        try {
            TestPaths::load(program.string().c_str());
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        return "loaded";
    }
};

TEST_F(TestPathsTest, NamesTheFilesOfTheTreeThatBuiltTheProgram) {
    EXPECT_TRUE(std::filesystem::is_directory(TestPaths::getData() / "fonts"));
    EXPECT_TRUE(std::filesystem::is_regular_file(TestPaths::getToolingRoot() / "pyproject.toml"));
    EXPECT_TRUE(std::filesystem::is_directory(TestPaths::getDocs() / "lua-api"));
    EXPECT_TRUE(std::filesystem::is_regular_file(TestPaths::getNativeTestLibrary()));
    EXPECT_TRUE(std::filesystem::is_regular_file(TestPaths::getUv()));
}

// Every path of the file joins its folders with one separator and ends without one, so paths that a test builds from it and the messages that name them read as the system writes them.
TEST_F(TestPathsTest, NamesEveryPathInItsPlainForm) {
    const std::array paths{TestPaths::getData(), TestPaths::getUv(), TestPaths::getToolingRoot(), TestPaths::getShaderCompiler(), TestPaths::getDocs(), TestPaths::getNativeTestLibrary(), TestPaths::getNativeSearchFolder()};
    for (const std::filesystem::path& path : paths) {
        const std::string written = path.generic_string();
        // A path of a network share starts with two separators, which the search leaves out.
        EXPECT_EQ(written.find("//", 1), std::string::npos) << written;
        EXPECT_FALSE(written.ends_with('/')) << written;
    }
}

TEST_F(TestPathsTest, RefusesAProgramWithoutItsPathsFileOrWithADamagedOne) {
    const TemporaryDirectory folder;
    const std::filesystem::path data = TestPaths::getData();
    EXPECT_NE(refusal(folder.getPath() / "program").find("and the file is missing. Build the tests again."), std::string::npos);

    TestFiles::write(folder.getPath() / "program-paths.json", std::string_view("{\"data\": 4}"));
    EXPECT_NE(refusal(folder.getPath() / "program").find("that names the files of the tests is damaged. Build the tests again."), std::string::npos);
    EXPECT_EQ(TestPaths::getData(), data);
}

} // namespace haylen::test
