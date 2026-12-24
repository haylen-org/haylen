#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "PackedPointsPlugin.h"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/3d/gltf/GltfPlugin.hpp"
#include "haylen/3d/gltf/Limits.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

// Plugins of every language read extensions of glTF through `haylen.gltf.Extensions`, such as the packed points of a plugin of C, which every read of a file by the engine then unpacks.
class ContractExtensionsTest : public ::testing::Test {
  protected:
    [[nodiscard]] Document read(const test::GltfFiles::File& file, const Limits& limits = {}) {
        const std::vector<std::uint8_t> bytes = test::GltfFiles::glb(file);
        return Reader::read(bytes, "models/packed.glb", limits, fixture.engine().getService<GltfPlugin>().getExtensions().getSet());
    }

    // The sentence of the read that fails, or an empty text for one that succeeds.
    [[nodiscard]] std::string refusal(const test::GltfFiles::File& file, ReadError::Problem problem, const Limits& limits = {}) {
        try {
            static_cast<void>(read(file, limits));
        } catch (const ReadError& error) {
            EXPECT_EQ(error.getProblem(), problem) << error.what();
            return error.what();
        }

        return {};
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-packed-points", .entry = &haylen_plugin_c_packed_points}}}};
};

TEST_F(ContractExtensionsTest, APluginUnpacksTheVerticesOfAnExtension) {
    fixture.frames(1);
    test::GltfFiles::File file = test::GltfFiles::packedPoints();
    const Document document = read(file);
    EXPECT_EQ(AccessorReader::readFloats(document, 0), (std::vector<float>{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}));
    EXPECT_EQ(document.meshes[0].primitives[0].extensions.at("TEST_packed_points"), 3);

    // The bytes that a reader adds count toward the buffers that a read takes.
    EXPECT_NE(refusal(file, ReadError::Problem::LimitExceeded, {.maxBufferBytes = file.binary.size() + 16}), "");

    // Fewer points than the accessor holds fail the read, and so does a buffer view that the file lacks, which the message places in the file.
    file.document["bufferViews"][3]["byteLength"] = 6;
    EXPECT_NE(refusal(file, ReadError::Problem::ExtensionData), "");
    file.document["meshes"][0]["primitives"][0]["extensions"]["TEST_packed_points"]["bufferView"] = 40;
    const std::string missing = refusal(file, ReadError::Problem::ExtensionData);
    EXPECT_NE(missing.find("models/packed.glb"), std::string::npos) << missing;
    EXPECT_NE(missing.find("\"TEST_packed_points\" at \"/meshes/0/primitives/0\""), std::string::npos) << missing;
}

} // namespace haylen::gltf
