#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/io/Package.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Bakes the impostor of a red triangle that faces the positive z axis, whose back shows nothing.
class ImpostorBakerTest : public ::testing::Test {
  protected:
    ImpostorBakerTest() {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        file.document["materials"] = {{{"pbrMetallicRoughness", {{"baseColorFactor", {0.5, 0.0, 0.0, 1.0}}}}}};
        file.document["meshes"][0]["primitives"][0]["material"] = 0;
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("haylen.json", R"({"name": "Impostor Test", "identifier": "com.haylen.app.impostor"})");
        app.write("content/models/sail.glb", std::string(glb.begin(), glb.end()));
    }

    int run(const std::vector<std::string>& options) {
        std::vector<std::string> arguments{"impostors", "--app", app.getPath().generic_string(), "--model", "models/sail.glb"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

// The three by three views from above the horizon hold the view from the positive z axis at the right of the first row and the one from behind at the left of the last.
TEST_F(ImpostorBakerTest, WritesTheViewsOfTheModelIntoAFileThatTheRuntimeReads) {
    ASSERT_EQ(run({"--output", "far/sail.glb", "--views", "3", "--view-size", "32", "--hemisphere"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const graphics3d::ModelData3D model = graphics3d::ModelData3D::fromGltf(gltf::GltfReader3D::read(*package, "far/sail.glb"), {}, graphics::ImageDecoders{}, {});
    ASSERT_EQ(model.materials.size(), 1U);
    const graphics3d::ModelData3D::Material& material = model.materials[0];
    ASSERT_TRUE(material.impostor && material.impostor->normalDepthTexture && material.baseColorTexture);
    EXPECT_EQ(material.impostor->views, 3U);
    EXPECT_TRUE(material.impostor->hemisphere);
    EXPECT_NEAR(material.impostor->center.x, 0.5F, 1.0e-5F);
    EXPECT_NEAR(material.impostor->center.y, 0.5F, 1.0e-5F);

    const graphics::Image& colors = model.textures[*material.baseColorTexture].image.getImage();
    const graphics::Image& normals = model.textures[*material.impostor->normalDepthTexture].image.getImage();
    ASSERT_EQ(colors.getWidth(), 96);
    const math::Color color = colors.getPixel(76, 19);
    EXPECT_NEAR(color.getLinear().r, 0.5F, 0.01F);
    EXPECT_NEAR(color.g, 0.0F, 0.01F);
    EXPECT_EQ(color.a, 1.0F);
    const math::Color normal = normals.getPixel(76, 19);
    EXPECT_NEAR(normal.r, 0.5F, 0.01F);
    EXPECT_NEAR(normal.b, 1.0F, 0.01F);
    EXPECT_NEAR(normal.a, 0.5F, 0.01F);

    EXPECT_EQ(colors.getPixel(88, 7).a, 0.0F) << "The view shows a point beside the triangle.";
    EXPECT_EQ(colors.getPixel(19, 83).a, 0.0F) << "The view from behind shows the back of the triangle.";
    EXPECT_EQ(output.str().rfind("Baked 1 triangles into 9 views on images of 96 pixels along each side.\n", 0), 0U);
}

TEST_F(ImpostorBakerTest, RefusesWhatItCannotBake) {
    EXPECT_EQ(run({"--output", "far/sail.png"}), 1);
    EXPECT_EQ(errors.str(), "Error: The output \"far/sail.png\" is no GLB file. Name a \".glb\" file.\n");
    EXPECT_EQ(run({"--output", "far/sail.glb", "--views", "64", "--view-size", "1024"}), 1);
    EXPECT_NE(errors.str().find("make images of 65536 pixels, longer than the "), std::string::npos) << errors.str();
    EXPECT_FALSE(std::filesystem::exists(app.getPath() / "content" / "far" / "sail.glb"));
}

} // namespace haylen::tools::model
