#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>

#include "haylen/io/Path.hpp"
#include "platform/SdkShaders.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestPaths.hpp"

namespace haylen::platform {

// A player in the folder `bin` finds the shader packages of 3D in `share/haylen/shaders` next to that folder, the layout of an installed SDK.
class SdkShadersTest : public ::testing::Test {
  protected:
    test::TemporaryDirectory sdk;
};

TEST_F(SdkShadersTest, FindsTheShadersNextToTheFolderOfThePlayer) {
    sdk.write("bin/haylen", "player");
    EXPECT_EQ(SdkShaders::find(sdk.getPath() / "bin"), std::nullopt);

    sdk.write("share/haylen/shaders/" + std::string(io::Path::kShadersDirectory) + "/mesh3d.shader", "shader");
    const std::optional<std::filesystem::path> found = SdkShaders::find(sdk.getPath() / "bin");
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(*found, sdk.getPath() / "share" / "haylen" / "shaders");
}

#if defined(HAYLEN_TEST_PLAYERS)
// The tree that builds the players lays them out as the SDK does, so the desktop player and the headless player both draw 3D from a folder of an app in development.
TEST_F(SdkShadersTest, FindsTheShadersOfTheTreeFromBothPlayers) {
    for (const std::filesystem::path& folder : {test::TestPaths::getPlayerFolder(), test::TestPaths::getHeadlessPlayerFolder()}) {
        EXPECT_TRUE(SdkShaders::find(folder).has_value()) << folder;
    }
}
#endif

} // namespace haylen::platform
