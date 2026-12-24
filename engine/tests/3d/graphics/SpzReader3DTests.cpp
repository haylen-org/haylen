#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/GltfSplats3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/core/Json.hpp"
#include "support/GltfFiles.hpp"
#include "support/SpzFiles.hpp"

namespace haylen::graphics3d {

// Reads compressed gaussian splats of every version of SPZ, on their own and in a glTF file, and refuses every damaged file.
class SpzReader3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 0.005F;

    [[nodiscard]] static SplatData3D read(const std::vector<std::uint8_t>& bytes, SplatData3D::Axes axes = SplatData3D::Axes::RightUpBack) {
        return SplatData3D::fromSpz(bytes, "scan.spz", axes);
    }

    static void expectNear(math::Vec3 value, math::Vec3 expected) {
        EXPECT_NEAR(value.x, expected.x, kTolerance);
        EXPECT_NEAR(value.y, expected.y, kTolerance);
        EXPECT_NEAR(value.z, expected.z, kTolerance);
    }

    static void expectDamaged(const std::vector<std::uint8_t>& bytes) {
        try {
            static_cast<void>(read(bytes));
            ADD_FAILURE() << "A damaged file of " << bytes.size() << " bytes reads.";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), "The splats of \"scan.spz\" are damaged or in a version of SPZ that Haylen does not read. Export them again from the tool that made them.");
        }
    }

    static void expectDamaged(const test::SpzFiles::File& file) {
        expectDamaged(test::SpzFiles::write(file));
    }

    [[nodiscard]] static gltf::GltfDocument3D readGltf(const test::GltfFiles::File& file) {
        return gltf::GltfReader3D::read(test::GltfFiles::glb(file), "models/scan.glb");
    }
};

TEST_F(SpzReader3DTest, ReadsEveryVersion) {
    for (const std::uint32_t version : {1U, 2U, 3U, 4U}) {
        SCOPED_TRACE(version);
        const SplatData3D cloud = read(test::SpzFiles::write(test::SpzFiles::two(version)));
        ASSERT_EQ(cloud.size(), 2U);
        ASSERT_EQ(cloud.degree, 1);
        EXPECT_NO_THROW(cloud.validate());
        EXPECT_EQ(cloud.colorSpace, SplatData3D::ColorSpace::Srgb);
        expectNear(cloud.positions[0], {1.0F, 2.0F, 3.0F});
        expectNear(cloud.positions[1], {-0.5F, 0.0F, 0.25F});
        EXPECT_NEAR(cloud.rotations[0].w, 1.0F, kTolerance);
        EXPECT_NEAR(cloud.rotations[1].y, std::sqrt(0.5F), kTolerance);
        EXPECT_NEAR(cloud.rotations[1].w, std::sqrt(0.5F), kTolerance);
        EXPECT_FLOAT_EQ(cloud.opacities[0], 1.0F);
        EXPECT_FLOAT_EQ(cloud.opacities[1], 0.2F);
        expectNear(cloud.scales[0], {1.0F, 1.0F, 1.0F});
        expectNear(cloud.scales[1], {std::exp(-1.0F), std::exp(-1.0F), std::exp(-1.0F)});
        expectNear(cloud.harmonics[0], {0.5F / 0.15F, -0.5F / 0.15F, -0.3F / 0.15F});
        expectNear(cloud.harmonics[1], {0.5F, 0.0F, 0.0F});
        expectNear(cloud.harmonics[2], {0.0F, 0.5F, 0.0F});
        expectNear(cloud.harmonics[3], {0.0F, 0.0F, 0.5F});
        expectNear(cloud.harmonics[5], {0.0F, 0.0F, 0.0F});
    }
}

// The axes of glTF lie half a turn around `y` from those of the file, which turns the centers, the rotations and the harmonics along `x` and `z`.
TEST_F(SpzReader3DTest, TurnsTheCloudIntoOtherAxes) {
    test::SpzFiles::File file = test::SpzFiles::two(4);
    const SplatData3D cloud = read(test::SpzFiles::write(file), SplatData3D::Axes::LeftUpFront);
    expectNear(cloud.positions[0], {-1.0F, 2.0F, -3.0F});
    EXPECT_NEAR(cloud.rotations[1].y, std::sqrt(0.5F), kTolerance);
    expectNear(cloud.harmonics[1], {0.5F, 0.0F, 0.0F});
    expectNear(cloud.harmonics[2], {0.0F, -0.5F, 0.0F});
    expectNear(cloud.harmonics[3], {0.0F, 0.0F, -0.5F});

    // Every coefficient of the first to the fourth degree is one half, and the ones whose functions change their sign as `x` and `z` do turn below 0.
    file.degree = 4;
    file.harmonics.assign(std::size_t{2} * 72, 192);
    const SplatData3D high = read(test::SpzFiles::write(file), SplatData3D::Axes::LeftUpFront);
    ASSERT_EQ(high.harmonics.size(), 50U);
    const std::string signs = "+----++++++--------+++++";
    for (std::size_t index = 0; index < signs.size(); ++index) {
        EXPECT_FLOAT_EQ(high.harmonics[index + 1].x, signs[index] == '+' ? 0.5F : -0.5F) << index;
    }
}

// The extensions of other tools lie after the values of a file of gzip, and between the header and the table and in frames that Zstandard skips in a file of version 4.
TEST_F(SpzReader3DTest, LeavesTheExtensionsOfOtherToolsAlone) {
    test::SpzFiles::File old = test::SpzFiles::two(3);
    old.flags = 2;
    old.harmonics.insert(old.harmonics.end(), 40, 7);
    EXPECT_EQ(read(test::SpzFiles::write(old)).size(), 2U);
    old.flags = 0;
    expectDamaged(old);

    test::SpzFiles::File file = test::SpzFiles::two(4);
    file.flags = 2;
    std::vector<std::uint8_t> bytes = test::SpzFiles::write(file);
    constexpr std::size_t kTableOffset = 16;
    constexpr std::size_t kLastEntry = 32 + 5 * 16;
    const std::vector<std::uint8_t> skipped{0x53, 0x2A, 0x4D, 0x18, 3, 0, 0, 0, 1, 2, 3};
    bytes.insert(bytes.end(), skipped.begin(), skipped.end());
    bytes[kLastEntry] = static_cast<std::uint8_t>(bytes[kLastEntry] + skipped.size());
    const std::vector<std::uint8_t> records(12, 9);
    bytes.insert(bytes.begin() + 32, records.begin(), records.end());
    bytes[kTableOffset] = static_cast<std::uint8_t>(32 + records.size());
    const SplatData3D cloud = read(bytes);
    expectNear(cloud.harmonics[3], {0.0F, 0.0F, 0.5F});
}

TEST_F(SpzReader3DTest, RefusesEveryCutOfAFile) {
    for (const std::uint32_t version : {1U, 2U, 3U, 4U}) {
        SCOPED_TRACE(version);
        const std::vector<std::uint8_t> bytes = test::SpzFiles::write(test::SpzFiles::two(version));
        for (std::size_t size = 0; size < bytes.size(); ++size) {
            expectDamaged(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
        }
    }
}

// A flipped bit either changes a value that a gaussian still takes or damages the file.
TEST_F(SpzReader3DTest, SurvivesEveryFlippedBit) {
    for (const std::uint32_t version : {3U, 4U}) {
        const std::vector<std::uint8_t> bytes = test::SpzFiles::write(test::SpzFiles::two(version));
        for (std::size_t bit = 0; bit < bytes.size() * 8; ++bit) {
            std::vector<std::uint8_t> flipped = bytes;
            flipped[bit / 8] = static_cast<std::uint8_t>(flipped[bit / 8] ^ (1U << (bit % 8)));
            try {
                read(flipped).validate();
            } catch (const std::runtime_error&) {}
        }
    }
}

TEST_F(SpzReader3DTest, RefusesHeadersThatNoFileHolds) {
    test::SpzFiles::File empty{.version = 3};
    expectDamaged(empty);
    test::SpzFiles::File newer = test::SpzFiles::two(4);
    newer.version = 5;
    expectDamaged(newer);
    test::SpzFiles::File degree = test::SpzFiles::two(4);
    degree.degree = 5;
    expectDamaged(degree);
    test::SpzFiles::File fraction = test::SpzFiles::two(3);
    fraction.fractionalBits = 24;
    expectDamaged(fraction);

    // A count past what the bytes hold fails before the reader makes room for it.
    test::SpzFiles::File count = test::SpzFiles::two(3);
    count.count = 0xFFFFFFFFU;
    expectDamaged(count);
    test::SpzFiles::File more = test::SpzFiles::two(4);
    more.count = 3;
    expectDamaged(more);

    // The half floats of the first version hold no infinity.
    test::SpzFiles::File infinite = test::SpzFiles::two(1);
    infinite.positions[1] = 0x7C;
    expectDamaged(infinite);
}

// The compressed splats of a glTF file come in the axes of glTF, in display sRGB unless the file names another color space, for the points that its indices name.
TEST_F(SpzReader3DTest, ReadsTheCompressedSplatsOfAGltfFile) {
    const std::vector<std::uint8_t> spz = test::SpzFiles::write(test::SpzFiles::two(4));
    test::GltfFiles::File file = test::GltfFiles::compressedSplats(spz, 2);
    const gltf::GltfDocument3D document = readGltf(file);
    const auto& splatting = document.meshes.at(0).primitives.at(0).gaussianSplatting;
    ASSERT_TRUE(splatting.has_value());
    EXPECT_EQ(splatting->spzBufferView, std::optional<std::size_t>(3));
    EXPECT_TRUE(std::ranges::equal(document.getViewBytes(3), spz));
    const std::optional<SplatData3D> cloud = GltfSplats3D::read(document, 0);
    ASSERT_TRUE(cloud.has_value());
    ASSERT_EQ(cloud->size(), 2U);
    EXPECT_EQ(cloud->degree, 1);
    EXPECT_EQ(cloud->colorSpace, SplatData3D::ColorSpace::Srgb);
    expectNear(cloud->positions[0], {-1.0F, 2.0F, -3.0F});

    // Plain splats of degree 0 in the same mesh join the cloud with zeros for the coefficients they lack.
    test::GltfFiles::File mixed = test::GltfFiles::splats();
    const std::size_t offset = mixed.binary.size();
    mixed.binary.insert(mixed.binary.end(), spz.begin(), spz.end());
    mixed.binary.resize((mixed.binary.size() + 3) / 4 * 4);
    mixed.document["buffers"][0]["byteLength"] = mixed.binary.size();
    const core::Json view = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", spz.size()}};
    mixed.document["bufferViews"].push_back(view);
    const std::size_t place = mixed.document["bufferViews"].size() - 1;
    const core::Json accessor = {{"componentType", 5126}, {"count", 2}, {"type", "VEC3"}, {"min", {-8, -8, -8}}, {"max", {8, 8, 8}}};
    mixed.document["accessors"].push_back(accessor);
    core::Json primitive = file.document["meshes"][0]["primitives"][0];
    primitive["attributes"]["POSITION"] = mixed.document["accessors"].size() - 1;
    primitive["extensions"]["KHR_gaussian_splatting"]["extensions"]["KHR_gaussian_splatting_compression_spz_2"]["bufferView"] = place;
    mixed.document["meshes"][0]["primitives"].push_back(primitive);
    mixed.document["extensionsUsed"] = file.document["extensionsUsed"];
    const std::optional<SplatData3D> joined = GltfSplats3D::read(readGltf(mixed), 0);
    ASSERT_TRUE(joined.has_value());
    ASSERT_EQ(joined->size(), 5U);
    EXPECT_EQ(joined->degree, 1);
    expectNear(joined->harmonics[0], {1.0F, 0.0F, 0.0F});
    expectNear(joined->harmonics[1], {0.0F, 0.0F, 0.0F});
    expectNear(joined->harmonics[13], {0.5F, 0.0F, 0.0F});
}

TEST_F(SpzReader3DTest, RefusesCompressedSplatsThatAGltfFileDescribesWrongly) {
    std::vector<std::uint8_t> spz = test::SpzFiles::write(test::SpzFiles::two(4));
    EXPECT_THROW(static_cast<void>(GltfSplats3D::read(readGltf(test::GltfFiles::compressedSplats(spz, 3)), 0)), gltf::GltfReadError3D);

    // The buffer view of the compressed splats holds no elements of accessors besides them.
    test::GltfFiles::File shared = test::GltfFiles::compressedSplats(spz, 2);
    shared.document["accessors"][3]["bufferView"] = 3;
    EXPECT_THROW(static_cast<void>(readGltf(shared)), gltf::GltfReadError3D);
    test::GltfFiles::File missing = test::GltfFiles::compressedSplats(spz, 2);
    missing.document["meshes"][0]["primitives"][0]["extensions"]["KHR_gaussian_splatting"]["extensions"]["KHR_gaussian_splatting_compression_spz_2"]["bufferView"] = 9;
    EXPECT_THROW(static_cast<void>(readGltf(missing)), gltf::GltfReadError3D);

    spz.resize(spz.size() - 1);
    EXPECT_THROW(static_cast<void>(GltfSplats3D::read(readGltf(test::GltfFiles::compressedSplats(spz, 2)), 0)), gltf::GltfReadError3D);
}

} // namespace haylen::graphics3d
