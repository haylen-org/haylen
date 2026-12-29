#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/NavMeshBackends3D.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tools::model {

// Bakes a yard of 30 by 30 meters, half grass and half lake, whose two halves a wall along x = 0 parts, besides a gap from z = 5 to z = 15 that a door fills.
class NavMeshBakerTest : public ::testing::Test {
  protected:
    NavMeshBakerTest() {
        app.write("haylen.json", R"({"name": "Bake Test", "identifier": "com.haylen.app.bake"})");
        writeYard();
    }

    // Writes the yard from two meshes of one meter, a floor and a box, which the nodes place and scale.
    void writeYard() const {
        std::vector<float> positions;
        for (int corner = 0; corner < 8; ++corner) {
            positions.insert(positions.end(), {(corner & 1) != 0 ? 0.5F : -0.5F, (corner & 2) != 0 ? 0.5F : -0.5F, (corner & 4) != 0 ? 0.5F : -0.5F});
        }
        positions.insert(positions.end(), {-0.5F, 0.0F, -0.5F, -0.5F, 0.0F, 0.5F, 0.5F, 0.0F, 0.5F, 0.5F, 0.0F, -0.5F});

        test::GltfFiles::File file;
        const std::uint32_t positionsAt = test::GltfFiles::append(file.binary, positions);
        const std::uint32_t boxAt = test::GltfFiles::append(file.binary, kBoxTriangles);
        const std::uint32_t floorAt = test::GltfFiles::append(file.binary, kFloorTriangles);
        haylen::core::Json& document = file.document;
        document = {{"asset", {{"version", "2.0"}}}, {"scenes", {{{"nodes", {0, 1, 2, 3}}}}}};
        document["buffers"] = {{{"byteLength", file.binary.size()}}};
        document["bufferViews"] = {{{"buffer", 0}, {"byteOffset", positionsAt}, {"byteLength", positions.size() * 4}}, {{"buffer", 0}, {"byteOffset", boxAt}, {"byteLength", kBoxTriangles.size() * 2}}, {{"buffer", 0}, {"byteOffset", floorAt}, {"byteLength", kFloorTriangles.size() * 2}}};
        document["accessors"] = {{{"bufferView", 0}, {"componentType", 5126}, {"count", positions.size() / 3}, {"type", "VEC3"}, {"min", {-0.5, -0.5, -0.5}}, {"max", {0.5, 0.5, 0.5}}}, {{"bufferView", 1}, {"componentType", 5123}, {"count", kBoxTriangles.size()}, {"type", "SCALAR"}}, {{"bufferView", 2}, {"componentType", 5123}, {"count", kFloorTriangles.size()}, {"type", "SCALAR"}}};
        document["meshes"] = {{{"name", "Box"}, {"primitives", {{{"attributes", {{"POSITION", 0}}}, {"indices", 1}}}}}, {{"name", "Floor"}, {"primitives", {{{"attributes", {{"POSITION", 0}}}, {"indices", 2}}}}}};
        document["nodes"] = {
            {{"name", "Grass"}, {"mesh", 1}, {"translation", {-7.5, 0.0, 0.0}}, {"scale", {15.0, 1.0, 30.0}}},
            {{"name", "Lake"}, {"mesh", 1}, {"translation", {7.5, 0.0, 0.0}}, {"scale", {15.0, 1.0, 30.0}}},
            {{"name", "Wall"}, {"mesh", 0}, {"translation", {0.0, 1.5, -5.0}}, {"scale", {0.5, 3.0, 20.0}}},
            {{"name", "Door"}, {"mesh", 0}, {"translation", {0.0, 1.5, 10.0}}, {"scale", {0.5, 3.0, 10.0}}},
        };
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/levels/yard.glb", std::string(glb.begin(), glb.end()));
    }

    // Bakes the yard with the options and reads the file that the tool wrote, as an app does.
    [[nodiscard]] navigation3d::NavMesh3D bake(const std::vector<std::string>& options) {
        std::vector<std::string> arguments{"navmesh", "--app", app.getPath().generic_string(), "--model", "levels/yard.glb", "--output", "levels/yard.navmesh3d"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        std::ostringstream errors;
        output.str("");
        EXPECT_EQ(ModelTool(output, errors).run(arguments), 0) << errors.str();
        const std::vector<std::uint8_t> bytes = test::TestFiles::read(app.getPath() / "content/levels/yard.navmesh3d");
        return navigation3d::NavMesh3D::decode(test::NavMeshBackends3D::getRecast(), bytes, "levels/yard.navmesh3d");
    }

    // The twelve triangles of a box of eight corners, numbered by their bits along x, y and z, and the two of a floor that faces up, whose corners follow those of the box.
    static constexpr std::array<std::uint16_t, 36> kBoxTriangles{0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    static constexpr std::array<std::uint16_t, 6> kFloorTriangles{8, 9, 10, 8, 10, 11};

    static constexpr math::Vec3 kOnGrass{-10.0F, 0.0F, -10.0F};
    static constexpr math::Vec3 kOnLake{10.0F, 0.0F, -10.0F};

    test::TemporaryDirectory app;
    std::ostringstream output;
};

TEST_F(NavMeshBakerTest, WalksThroughTheDoorOnlyWhenTheAppMovesIt) {
    const navigation3d::NavMesh3D closed = bake({});
    EXPECT_EQ(closed.findPath(kOnGrass, kOnLake).status, navigation3d::NavMesh3D::Path::Status::Partial);

    const navigation3d::NavMesh3D open = bake({"--moving", "Door", "--areas", "Lake=water", "--agent-radius", "0.4", "--no-filter-ledges"});
    EXPECT_TRUE(output.str().starts_with("Left out the node \"Door\", since it moves or the file hides it.\nBaked 16 triangles into ")) << output.str();
    EXPECT_FLOAT_EQ(open.getSettings().agentRadius, 0.4F);
    EXPECT_FALSE(open.getSettings().filterLedges);

    const navigation3d::NavMesh3D::Path path = open.findPath(kOnGrass, kOnLake);
    ASSERT_EQ(path.status, navigation3d::NavMesh3D::Path::Status::Complete);
    EXPECT_GT(std::ranges::max(path.points, {}, &math::Vec3::z).z, 5.0F);

    const auto grass = open.findNearest(kOnGrass);
    const auto lake = open.findNearest(kOnLake);
    ASSERT_TRUE(grass && lake);
    EXPECT_EQ(grass->area, open.getArea("ground"));
    EXPECT_EQ(lake->area, open.getArea("water"));
}

} // namespace haylen::tools::model
