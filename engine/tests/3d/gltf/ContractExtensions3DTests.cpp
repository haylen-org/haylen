#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "PackedPointsPlugin.h"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

// Plugins of every language read extensions of glTF through `haylen.gltf.Extensions3D`, such as the packed points of a plugin of C, which every read of a file by the engine then unpacks.
class ContractExtensions3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] GltfDocument3D read(const test::GltfFiles::File& file, const GltfLimits3D& limits = {}) {
        const std::vector<std::uint8_t> bytes = test::GltfFiles::glb(file);
        return GltfReader3D::read(bytes, "models/packed.glb", limits, fixture.engine().getService<Gltf3DPlugin>().getExtensions().getSet());
    }

    // The sentence of the read that fails, or an empty text for one that succeeds.
    [[nodiscard]] std::string refusal(const test::GltfFiles::File& file, GltfReadError3D::Problem problem, const GltfLimits3D& limits = {}) {
        try {
            static_cast<void>(read(file, limits));
        } catch (const GltfReadError3D& error) {
            EXPECT_EQ(error.getProblem(), problem) << error.what();
            return error.what();
        }

        return {};
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-packed-points", .entry = &haylen_plugin_c_packed_points}}}};
};

TEST_F(ContractExtensions3DTest, APluginUnpacksTheVerticesOfAnExtension) {
    fixture.frames(1);
    test::GltfFiles::File file = test::GltfFiles::packedPoints();
    const GltfDocument3D document = read(file);
    EXPECT_EQ(AccessorReader3D::readFloats(document, 0), (std::vector<float>{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}));
    EXPECT_EQ(document.meshes[0].primitives[0].extensions.at("TEST_packed_points"), 3);

    // The bytes that a reader adds count toward the buffers that a read takes.
    EXPECT_NE(refusal(file, GltfReadError3D::Problem::LimitExceeded, {.maxBufferBytes = file.binary.size() + 16}), "");

    // Fewer points than the accessor holds fail the read, and so does a buffer view that the file lacks, which the message places in the file.
    file.document["bufferViews"][3]["byteLength"] = 6;
    EXPECT_NE(refusal(file, GltfReadError3D::Problem::ExtensionData), "");
    file.document["meshes"][0]["primitives"][0]["extensions"]["TEST_packed_points"]["bufferView"] = 40;
    const std::string missing = refusal(file, GltfReadError3D::Problem::ExtensionData);
    EXPECT_NE(missing.find("models/packed.glb"), std::string::npos) << missing;
    EXPECT_NE(missing.find("\"TEST_packed_points\" at \"/meshes/0/primitives/0\""), std::string::npos) << missing;
}

// The packed file loads as a model, whose mesh takes the size of the unpacked points, also in a load that streams its textures.
TEST_F(ContractExtensions3DTest, AFileThatAPluginUnpacksLoadsAsAModel) {
    fixture.frames(1);
    fixture.package().setFile("content/packed.glb", test::GltfFiles::glb(test::GltfFiles::packedPoints()));
    for (const bool stream : {false, true}) {
        const auto model = fixture.engine().getAssets().load<graphics3d::Model3D>("model3d", "packed.glb", core::Json{{"stream", stream}});
        ASSERT_EQ(model.getMeshes().size(), 1U);
        EXPECT_FLOAT_EQ(model.getMeshes()[0].getBox().max.x, 1.0F);
        EXPECT_FLOAT_EQ(model.getMeshes()[0].getBox().max.y, 1.0F);
    }
}

} // namespace haylen::gltf
