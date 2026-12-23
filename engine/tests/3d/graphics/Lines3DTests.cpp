#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows lines in a render world and sends rays at them.
class Lines3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<Lines3D> add(Lines3D::Options options) {
        std::shared_ptr<Lines3D> lines = app.engine().getService<Graphics3DPlugin>().createLines(std::move(options));
        world.addPart(lines);
        world.prepareParts();
        return lines;
    }

    [[nodiscard]] static std::shared_ptr<const LineData3D> share(LineData3D data) {
        return std::make_shared<const LineData3D>(std::move(data));
    }

    // A ray from 5 meters in front of the plane of the lines straight at a point of it.
    [[nodiscard]] static math::Ray3D aim(float x, float y) {
        return {{x, y, 5.0F}, {0.0F, 0.0F, -1.0F}};
    }

    test::EngineFixture app;
    RenderWorld3D world;
};

// A ray meets a line within its width as the person sees it and within the thresholds past its edge, and tells the point of the line and the place of the point that its segment starts at.
TEST_F(Lines3DTest, MeetsRaysWithinItsWidthAndTheThresholds) {
    const std::shared_ptr<Lines3D> lines = add({.data = share({.points = {{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 4.0F, 0.0F}}}), .width = 2.0F});
    EXPECT_FALSE(world.raycast(aim(0.0F, 0.0F), {}).has_value());

    Lines3D::Options options = lines->getOptions();
    options.draw.pickable = true;
    lines->setOptions(options);
    world.prepareParts();

    // From 10 meters, a view of 100 points and a right angle shows a point of the screen as 0.2 meters, so half of the width is 0.2 meters.
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    camera.fieldOfView = math::Math::kPi * 0.5F;
    const RenderWorld3D::RaycastOptions seen{.camera = &camera, .viewSize = {100.0F, 100.0F}};
    RenderWorld3D::RaycastOptions meters = seen;
    meters.threshold = 0.1F;
    RenderWorld3D::RaycastOptions points = seen;
    points.screenThreshold = 1.0F;
    struct Case {
        const char* name;
        float y;
        const RenderWorld3D::RaycastOptions& options;
        bool met;
    };

    const std::vector<Case> cases{{"Inside the width", -0.19F, seen, true}, {"Past the width", -0.21F, seen, false}, {"Within the meters", -0.29F, meters, true}, {"Past the meters", -0.31F, meters, false}, {"Within the points", -0.39F, points, true}, {"Past the points", -0.41F, points, false}};
    for (const Case& current : cases) {
        SCOPED_TRACE(current.name);
        const std::optional<RenderWorld3D::Hit> hit = world.raycast(aim(0.5F, current.y), current.options);
        ASSERT_EQ(hit.has_value(), current.met);
        if (hit) {
            EXPECT_EQ(world.findPart(hit->instance), lines);
            EXPECT_TRUE(math::Vec3::approximately(hit->point, {0.5F, 0.0F, 0.0F}));
        }
    }

    const std::optional<RenderWorld3D::Hit> second = world.raycast(aim(1.1F, 1.0F), seen);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->triangle, 1U);
    EXPECT_NEAR(second->uv.x, 0.25F, 1e-4F);
    EXPECT_NEAR(second->distance, 5.0F, 1e-4F);

    // Without a camera, a width in points of the screen has no size, while the meters reach the line still.
    EXPECT_FALSE(world.raycast(aim(0.5F, -0.05F), {}).has_value());
    EXPECT_TRUE(world.raycast(aim(0.5F, -0.05F), {.threshold = 0.1F}).has_value());
}

// The line right under the finger answers before a nearer one that only the threshold reaches, a width in meters grows with the scale of the lines, and pairs of points leave the gaps between them free.
TEST_F(Lines3DTest, PrefersTheLineUnderTheRay) {
    const LineData3D data{.points = {{-1.0F, 0.2F, 1.0F}, {1.0F, 0.2F, 1.0F}, {-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, .segments = true};
    static_cast<void>(add({.data = share(data), .width = 0.1F, .draw = {.screenSize = false, .pickable = true}, .transform = math::Mat4::compose({}, math::Quat::identity(), {2.0F, 2.0F, 2.0F})}));
    const std::optional<RenderWorld3D::Hit> under = world.raycast(aim(0.0F, 0.09F), {.threshold = 1.0F});
    ASSERT_TRUE(under.has_value());
    EXPECT_EQ(under->triangle, 2U);
    EXPECT_FALSE(world.raycast(aim(0.0F, 0.11F), {}).has_value());
    EXPECT_FALSE(world.raycast(aim(0.0F, 0.2F), {}).has_value());
}

// Lines of the same data draw one mesh, and those whose points move take a mesh of their own, which later points write into without a cost of memory.
TEST_F(Lines3DTest, WritesMovingPointsIntoAMeshOfItsOwn) {
    LineData3D data{.points = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}}};
    const std::shared_ptr<const LineData3D> shared = share(data);
    const std::shared_ptr<Lines3D> first = add({.data = shared, .width = 0.5F, .draw = {.screenSize = false}});
    static_cast<void>(add({.data = shared, .width = 0.5F, .draw = {.screenSize = false}}));
    ASSERT_EQ(world.size(), 2U);
    EXPECT_EQ(world.getInstances().meshes[0], world.getInstances().meshes[1]);

    first->setData(data);
    world.prepareParts();
    const Mesh3D own = world.getInstances().meshes[0];
    EXPECT_NE(own, world.getInstances().meshes[1]);

    // The null device keeps the room of its records from a frame to the next, so the frame after two moves counts the memory of the lines alone.
    for (const float height : {7.0F, 8.0F}) {
        data.points[2] = {2.0F, height, 0.0F};
        first->setData(data);
        world.prepareParts();
    }

    app.frames(1);
    data.points[2] = {2.0F, 9.0F, 0.0F};
    {
        const test::AllocationTracker tracker;
        first->setData(data);
        world.prepareParts();
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    EXPECT_EQ(world.getInstances().meshes[0], own);
    EXPECT_GE(own.getBox().max.y, 9.25F);
    EXPECT_EQ(shared->points[2], (math::Vec3{2.0F, 0.0F, 0.0F}));

    // Lines that shared the moving points and left keep none of them for those that share them after the next move.
    const std::shared_ptr<Lines3D> gone = add({.data = first->getOptions().data, .width = 0.5F, .draw = {.screenSize = false}});
    world.removePart(*gone);
    gone->setOptions({});
    data.points[2] = {2.0F, 20.0F, 0.0F};
    first->setData(data);
    static_cast<void>(add({.data = first->getOptions().data, .width = 0.5F, .draw = {.screenSize = false}}));
    EXPECT_GE(world.getInstances().meshes.back().getBox().max.y, 20.0F);

    // Lines without points leave the world, which keeps the other two.
    first->setData({});
    world.prepareParts();
    EXPECT_EQ(world.size(), 2U);
}

TEST_F(Lines3DTest, RefusesLinesThatNothingCanDraw) {
    constexpr float kNever = std::numeric_limits<float>::infinity();
    const std::vector<math::Vec3> points{{}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};
    // clang-format off
    const std::vector<LineData3D> refused{
        {.points = {{}, {kNever, 0.0F, 0.0F}}},
        {.points = points, .colors = {math::Color::white()}},
        {.points = points, .widths = {1.0F, -1.0F, 1.0F}},
        {.points = points, .starts = {1}},
        {.points = points, .starts = {0, 3}},
        {.points = points, .segments = true},
        {.points = {{}, {}}, .closed = true, .segments = true},
    };
    // clang-format on
    const std::shared_ptr<Lines3D> lines = add({.data = share({.points = points})});
    for (std::size_t index = 0; index < refused.size(); ++index) {
        SCOPED_TRACE(index);
        EXPECT_THROW(lines->setData(refused[index]), std::invalid_argument);
    }

    Graphics3DPlugin& graphics = app.engine().getService<Graphics3DPlugin>();
    EXPECT_THROW(static_cast<void>(graphics.createLines({.width = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createLines({.miterLimit = 0.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createLines({.dashes = {0.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createLines({.dashes = {1.0F, 1.0F, 1.0F, 1.0F, 1.0F}})), std::invalid_argument);
    EXPECT_EQ(lines->getOptions().data->points, points);
}

} // namespace haylen::graphics3d
