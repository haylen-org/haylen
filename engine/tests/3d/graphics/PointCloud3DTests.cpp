#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// Draws point clouds in a view from 5 meters in front of the plane of their points and sends rays at them, which meet only the points that draw.
class PointCloud3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(app.readShaders3D());
        camera.position = {0.0F, 0.0F, 5.0F};
        // clang-format off
        app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            if (beforeView) {
                beforeView();
            }

            if (frame++ % interval == 0) {
                engine.getService<Renderer3D>().render(world, camera);
            }

            if (afterView) {
                afterView();
            }
        }));
        // clang-format on
    }

    // The points of a square wall one meter wide and high from the zero of the world, with so many along each side.
    [[nodiscard]] static std::vector<math::Vec3> placeWall(int side) {
        std::vector<math::Vec3> points;
        const float gap = 1.0F / static_cast<float>(side);
        for (int row = 0; row < side; ++row) {
            for (int column = 0; column < side; ++column) {
                points.push_back({static_cast<float>(column) * gap, static_cast<float>(row) * gap, 0.0F});
            }
        }

        return points;
    }

    [[nodiscard]] static std::shared_ptr<const PointCloudData3D> makeWall(int side) {
        return PointCloudData3D::create({.points = placeWall(side)});
    }

    // A file with the octree of a wall, whose nodes are many more than the kit reads at once.
    [[nodiscard]] test::GltfFiles::File makeScan() const {
        std::vector<float> positions;
        for (const std::uint32_t point : scan.order) {
            positions.insert(positions.end(), {scanned[point].x, scanned[point].y, scanned[point].z});
        }

        test::GltfFiles::File file = test::GltfFiles::pointOctree();
        core::Json& primitive = file.document["meshes"][0]["primitives"][0];
        const std::size_t accessor = test::GltfFiles::addAccessor(file, positions, "VEC3", scan.order.size());
        const math::Box3D bounds = math::Box3D::bounds(scanned);
        file.document["accessors"][accessor].update({{"min", {bounds.min.x, bounds.min.y, bounds.min.z}}, {"max", {bounds.max.x, bounds.max.y, bounds.max.z}}});
        primitive["attributes"] = {{"POSITION", accessor}};

        const std::vector<std::uint8_t> table = scan.octree.write();
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", file.binary.size()}, {"byteLength", table.size()}});
        file.binary.insert(file.binary.end(), table.begin(), table.end());
        file.document["buffers"][0]["byteLength"] = file.binary.size();

        const PointOctree3D::Node& root = scan.octree.getNodes().front();
        primitive["extensions"]["HAYLEN_point_octree"] = {{"bufferView", file.document["bufferViews"].size() - 1}, {"corner", {root.corner.x, root.corner.y, root.corner.z}}, {"size", root.size}};
        return file;
    }

    std::shared_ptr<PointCloud3D> add(PointCloud3D::Options options) {
        std::shared_ptr<PointCloud3D> cloud = app.engine().getService<Graphics3DPlugin>().createPointCloud(std::move(options));
        world->addPart(cloud);
        return cloud;
    }

    [[nodiscard]] std::optional<RenderWorld3D::Hit> shoot(math::Vec3 at) const {
        return world->raycast(math::Ray3D{{at.x, at.y, 5.0F}, {0.0F, 0.0F, -1.0F}}, {});
    }

    // Whether rays meet the first and the last point of each node of the scan, which lie in that node alone. The last nodes come from the file last, so a check that comes too early ends at its first rays.
    [[nodiscard]] bool drawsEveryNode() const {
        const std::span<const PointOctree3D::Node> nodes = scan.octree.getNodes();
        return std::ranges::all_of(nodes.rbegin(), nodes.rend(), [this](const PointOctree3D::Node& node) { return drawsPoint(node.firstPoint + node.count - 1U) && drawsPoint(node.firstPoint); });
    }

    [[nodiscard]] bool drawsPoint(std::uint32_t place) const {
        const math::Vec3 point = scanned[scan.order[place]];
        const std::optional<RenderWorld3D::Hit> hit = shoot(point);
        return hit && (hit->point - point).getLength() < 1e-4F;
    }

    [[nodiscard]] std::map<std::string, std::string> makeFiles() const {
        const std::vector<std::uint8_t> cloud = test::GltfFiles::glb(test::GltfFiles::pointOctree());
        const std::vector<std::uint8_t> streamed = test::GltfFiles::glb(makeScan());
        return {{"content/models/cloud.glb", std::string(cloud.begin(), cloud.end())}, {"content/models/scan.glb", std::string(streamed.begin(), streamed.end())}};
    }

    static constexpr int kScanSide = 160;

    // The points of the scan and their octree, which its file holds.
    std::vector<math::Vec3> scanned = placeWall(kScanSide);
    PointOctree3D::Build scan = PointOctree3D::build(scanned);
    test::EngineFixture app{makeFiles()};

    // What the app does in a frame before its view, once the points have made room for others.
    std::function<void()> beforeView;

    // What the app does in a frame after its view, before the frame draws it.
    std::function<void()> afterView;

    // The view draws in one frame of so many, as the picture of a camera on a wall may.
    int interval = 1;
    int frame = 0;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A wall of ten thousand points draws where the app put them, moves with its transform and leaves the world without a trace.
TEST_F(PointCloud3DTest, MeetsRaysWhereItsPointsDraw) {
    const std::shared_ptr<PointCloud3D> cloud = add({.data = makeWall(100), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}});
    app.frames(3);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    const std::optional<RenderWorld3D::Hit> hit = shoot({0.42F, 0.17F, 0.0F});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(world->findPart(hit->instance), cloud);
    EXPECT_LT((hit->point - math::Vec3{0.42F, 0.17F, 0.0F}).getLength(), 1e-4F);
    EXPECT_FALSE(shoot({-0.5F, 0.17F, 0.0F}).has_value());

    cloud->setTransform(math::Mat4::compose({-0.7F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    app.frames(2);
    EXPECT_TRUE(shoot({-0.5F, 0.17F, 0.0F}).has_value());
    EXPECT_FALSE(shoot({0.42F, 0.17F, 0.0F}).has_value());

    world->removePart(*cloud);
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
}

// The points of a model that loads with the option `stream` come from its file once a view needs them, and the frames until then are incomplete, so no splash screen gives way to an empty cloud.
TEST_F(PointCloud3DTest, BringsThePointsOfAStreamedFileOnceAViewNeedsThem) {
    const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/cloud.glb", core::Json{{"stream", true}});
    ASSERT_NE(model.getPointCloud(0), nullptr);
    EXPECT_EQ(model.getPointCloud(0)->getPointCount(), 3U);
    add({.data = model.getPointCloud(0), .draw = {.screenSize = false, .pickable = true}});
    EXPECT_FALSE(shoot({1.0F, 0.0F, 0.0F}).has_value());

    // The last frame before the cloud came was complete, so the wait counts from the first view that saw the cloud.
    const int before = frame;
    ASSERT_TRUE(app.frameUntil([this, before] { return frame > before && app.engine().isFrameComplete(); }));
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    EXPECT_TRUE(shoot({1.0F, 0.0F, 0.0F}).has_value());
    EXPECT_TRUE(shoot({0.0F, 1.0F, 0.0F}).has_value());
}

// A view that holds still goes on until every point that it needs came from the file, also where all the reads at once end in one frame.
TEST_F(PointCloud3DTest, BringsEveryPointOfAStreamedFileToAStillView) {
    const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/scan.glb", core::Json{{"stream", true}});
    add({.data = model.getPointCloud(0), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}});
    EXPECT_TRUE(app.frameUntil([this] { return drawsEveryNode(); }));
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
}

// The points that arrive in the frames between two views wait for the next one, so a view that draws only every few frames shows all of them, too.
TEST_F(PointCloud3DTest, BringsEveryPointOfAStreamedFileToAViewOfEveryFourthFrame) {
    interval = 4;
    const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/scan.glb", core::Json{{"stream", true}});
    add({.data = model.getPointCloud(0), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}});
    EXPECT_TRUE(app.frameUntil([this] { return drawsEveryNode(); }));
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
}

// A cloud that loses its points after the view of the frame saw it shows nothing, and the cloud beside it still draws.
TEST_F(PointCloud3DTest, DrawsTheOthersOnceACloudLosesItsPointsAfterTheView) {
    const PointCloud3D::Options wall{.data = makeWall(100), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}};
    PointCloud3D::Options beside = wall;
    beside.transform = math::Mat4::compose({-1.5F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const std::shared_ptr<PointCloud3D> cloud = add(wall);
    add(beside);
    afterView = [&cloud] { cloud->setOptions({}); };
    app.frames(3);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    EXPECT_FALSE(shoot({0.5F, 0.5F, 0.0F}).has_value());
    EXPECT_TRUE(shoot({-1.0F, 0.5F, 0.0F}).has_value());
}

// Two clouds that stand still in a still view cost no memory in the frames that repeat, once every pool grew.
TEST_F(PointCloud3DTest, DrawsAStillViewWithoutAllocating) {
    add({.data = makeWall(100), .draw = {.screenSize = false}});
    add({.data = makeWall(60), .draw = {.screenSize = false}});
    app.frames(60);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();

    const test::AllocationTracker tracker;
    app.frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// Between two frames a cloud may lose points that the last frame drew, to other data or to a smaller count of the app, and a ray then meets only those that are still there. The wall fills the first texture of the points and one node of the second, near its far corner, which leaves with the smaller count.
TEST_F(PointCloud3DTest, MeetsNoRayWithPointsThatLeft) {
    constexpr int kSide = 480;
    constexpr int kShots = 16;
    const PointCloud3D::Options wall{.data = makeWall(kSide), .pixelSpacing = 0.01F, .draw = {.screenSize = false, .pickable = true}};
    const std::shared_ptr<PointCloud3D> cloud = add(wall);
    app.frames(10);
    ASSERT_TRUE(shoot({0.5F, 0.5F, 0.0F}).has_value());

    // clang-format off
    std::size_t shots = 0;
    beforeView = [&] {
        for (int step = 0; step < kShots; ++step) {
            const float at = (static_cast<float>(step) + 0.5F) / static_cast<float>(kShots);
            const std::optional<RenderWorld3D::Hit> hit = shoot({at, at, 0.0F});
            ++shots;
            if (hit) {
                EXPECT_LT((hit->point - math::Vec3{at, at, 0.0F}).getLength(), 0.05F);
            }
        }
    };
    // clang-format on
    app.engine().getService<Graphics3DPlugin>().setMaxPoints(10000);
    app.frames(2);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    EXPECT_GT(shots, 0U);
    beforeView = nullptr;

    PointCloud3D::Options other = wall;
    other.data = makeWall(10);
    cloud->setOptions(other);
    EXPECT_FALSE(shoot({0.5F, 0.5F, 0.0F}).has_value());
    app.frames(2);
    EXPECT_TRUE(shoot({0.5F, 0.5F, 0.0F}).has_value());

    other.data = nullptr;
    cloud->setOptions(other);
    EXPECT_FALSE(shoot({0.5F, 0.5F, 0.0F}).has_value());
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
}

// A cloud that leaves while its points are on their way from the file leaves nothing in memory once they arrive.
TEST_F(PointCloud3DTest, LetsGoOfACloudThatLeavesWhileItsPointsLoad) {
    std::shared_ptr<PointCloud3D> cloud;
    std::weak_ptr<const PointCloudData3D> data;
    {
        const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "models/cloud.glb", core::Json{{"stream", true}});
        cloud = add({.data = model.getPointCloud(0), .draw = {.screenSize = false}});
        data = model.getPointCloud(0);
    }

    app.frames(1);
    EXPECT_FALSE(app.engine().isFrameComplete());
    world->removePart(*cloud);
    cloud.reset();
    // clang-format off
    EXPECT_TRUE(app.frameUntil([this, &data] {
        static_cast<void>(app.engine().getAssets().releaseUnused());
        return data.expired();
    }));
    // clang-format on
}

TEST_F(PointCloud3DTest, RefusesWhatNothingCanDraw) {
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(PointCloudData3D::create({.points = {{}, {}}, .normals = {{}}})), std::invalid_argument);
    EXPECT_THROW(add({.pixelSpacing = 0.0F}), std::invalid_argument);
    EXPECT_THROW(add({.size = -1.0F}), std::invalid_argument);
}

} // namespace haylen::graphics3d
