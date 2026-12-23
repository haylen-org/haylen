#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Bakes the clips of a character of the glTF test files into a file of the content of an app.
class VertexAnimationBakerTest : public ::testing::Test {
  protected:
    VertexAnimationBakerTest() {
        app.write("haylen.json", R"({"name": "Crowd Test", "identifier": "com.haylen.app.crowd"})");
        app.write("content/models/fan.glb", readFile(test::GltfFiles::getFolder() / "content" / "character.glb"));
    }

    [[nodiscard]] static std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        EXPECT_TRUE(file.is_open()) << path;
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    int run(const std::vector<std::string>& options) {
        std::vector<std::string> arguments{"vertex-animation", "--app", app.getPath().generic_string(), "--model", "models/fan.glb"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(VertexAnimationBakerTest, WritesTheClipsIntoAFileThatTheRuntimeReads) {
    ASSERT_EQ(run({"--output", "crowd/fan.vertexanimation", "--frames-per-second", "10", "--held-clips", "Wave", "--levels", "1"}), 0) << errors.str();

    const std::string written = readFile(app.getPath() / "content" / "crowd" / "fan.vertexanimation");
    const std::vector<std::uint8_t> bytes(written.begin(), written.end());
    const auto animation = graphics3d::VertexAnimationData3D::decode(bytes, "crowd/fan.vertexanimation");
    ASSERT_EQ(animation.getClips().size(), 1U);
    EXPECT_EQ(animation.getClips()[0].name, "Wave");
    EXPECT_FALSE(animation.getClips()[0].loop);
    EXPECT_TRUE(animation.getMesh().tangents.empty());
    EXPECT_EQ(output.str().rfind("Baked the clip \"Wave\" of ", 0), 0U);
    EXPECT_NE(output.str().find("into \"crowd/fan.vertexanimation\" in " + std::to_string(bytes.size()) + " bytes."), std::string::npos);
}

TEST_F(VertexAnimationBakerTest, RefusesWhatItCannotBake) {
    EXPECT_EQ(run({"--output", "crowd/fan.glb"}), 1);
    EXPECT_EQ(errors.str(), "Error: The output \"crowd/fan.glb\" is no vertex animation. Name a \".vertexanimation\" file.\n");
    EXPECT_EQ(run({"--output", "crowd/fan.vertexanimation", "--clips", "Wave,Run"}), 1);
    EXPECT_EQ(errors.str(), "Error: The model \"models/fan.glb\" has no clip named \"Run\".\n");
    EXPECT_EQ(run({"--output", "crowd/fan.vertexanimation", "--levels", "9"}), 1);
    EXPECT_EQ(errors.str(), "Error: The option \"--levels\" takes 0 to 8, not 9.\n");
    EXPECT_FALSE(std::filesystem::exists(app.getPath() / "content" / "crowd" / "fan.vertexanimation"));
}

} // namespace haylen::tools::model
