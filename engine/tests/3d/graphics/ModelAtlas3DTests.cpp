#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "3d/graphics/CellShelves3D.hpp"
#include "3d/graphics/ModelReach3D.hpp"
#include "3d/graphics/SunShift3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Checks how a model atlas finds the room of its pictures, how large they are and where they lie in a page, without a GPU.
class ModelAtlas3DTest : public ::testing::Test {
  protected:
    // A ball of half a meter on a node that a clip raises by 2 meters and moves 3 meters to the side.
    [[nodiscard]] static ModelData3D makeJumpingBall() {
        ModelData3D model;
        ModelData3D::Mesh& mesh = model.meshes.emplace_back();
        mesh.data = Primitives3D::sphere({.radius = 0.5F});
        mesh.materials = {std::nullopt};
        model.nodes.push_back({.name = "ball", .mesh = 0});
        model.scenes.push_back({.roots = {0}});
        std::vector<animation3d::Track3D> tracks;
        tracks.push_back(animation3d::Track3D({.target = "ball", .property = "position", .type = animation3d::Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 3.0F, 2.0F, 0.0F}}));
        model.clips.push_back(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "jump", .tracks = std::move(tracks)})));
        return model;
    }

    [[nodiscard]] float draw(float low, float high) {
        return low + (high - low) * static_cast<float>(random() % 10001) / 10000.0F;
    }

    // Whether the line through a point along the sun meets the upright cylinder of a model that stands at an origin.
    [[nodiscard]] static bool meets(const math::Vec3& point, const math::Vec3& sun, const math::Vec3& origin, const ModelReach3D::Reach& reach) {
        const math::Vec3 from = point - origin;
        const float a = sun.x * sun.x + sun.z * sun.z;
        const float b = from.x * sun.x + from.z * sun.z;
        const float inside = b * b - a * (from.x * from.x + from.z * from.z - reach.radius * reach.radius);
        if (inside <= 0.0F) {
            return false;
        }

        const float first = from.y + sun.y * (-b - std::sqrt(inside)) / a;
        const float last = from.y + sun.y * (-b + std::sqrt(inside)) / a;
        return std::min(first, last) < reach.top && std::max(first, last) > reach.bottom;
    }

    // A point on the rim of one end of the cylinder of a model that stands at an origin.
    [[nodiscard]] math::Vec3 drawRim(const math::Vec3& origin, const ModelReach3D::Reach& reach) {
        const float turn = draw(0.0F, 2.0F * math::Math::kPi);
        return origin + math::Vec3{std::cos(turn) * reach.radius, random() % 2 == 0 ? reach.top : reach.bottom, std::sin(turn) * reach.radius};
    }

    test::EngineFixture fixture;
    std::mt19937 random{7};
};

// The picture of a model holds it through its clips, so a jump that leaves the place of the model at rest is never cut.
TEST_F(ModelAtlas3DTest, MeasuresAModelThroughItsClips) {
    const Graphics3DPlugin& graphics = fixture.engine().getService<Graphics3DPlugin>();
    const std::optional<ModelReach3D::Reach> reach = ModelReach3D::measure(graphics.createModel(fixture.engine().getGraphics(), makeJumpingBall()));
    ASSERT_TRUE(reach.has_value());
    EXPECT_NEAR(reach->radius, 3.5F, 0.01F);
    EXPECT_NEAR(reach->bottom, -0.5F, 0.01F);
    EXPECT_NEAR(reach->top, 2.5F, 0.01F);
}

// The cells of a page never lie over each other while models of many sizes come and go, and a page whose cells all left takes one as large as itself again.
TEST_F(ModelAtlas3DTest, KeepsTheCellsOfAPageApart) {
    constexpr int kSide = 512;
    CellShelves3D shelves(kSide);
    std::vector<math::Rect2D> cells;
    for (int step = 0; step < 2000; ++step) {
        if (!cells.empty() && random() % 3 == 0) {
            const std::size_t left = random() % cells.size();
            shelves.give(cells[left]);
            cells.erase(cells.begin() + static_cast<std::ptrdiff_t>(left));
            continue;
        }

        const int width = 8 + static_cast<int>(random() % 90);
        const int height = 8 + static_cast<int>(random() % 90);
        const std::optional<math::Vec2> corner = shelves.take(width, height);
        if (!corner) {
            continue;
        }

        const math::Rect2D cell{corner->x, corner->y, static_cast<float>(width), static_cast<float>(height)};
        ASSERT_TRUE(cell.x >= 0.0F && cell.y >= 0.0F && cell.getRight() <= kSide && cell.getBottom() <= kSide);
        ASSERT_TRUE(std::ranges::none_of(cells, [&cell](const math::Rect2D& other) { return cell.intersects(other); })) << "step " << step;
        cells.push_back(cell);
    }

    for (const math::Rect2D& cell : cells) {
        shelves.give(cell);
    }

    EXPECT_TRUE(shelves.take(kSide, kSide).has_value());
}

// Two models whose rooms only touch in the view never shade each other, whatever their sizes, the angle of the camera and the sun, and the room for a sun that turns holds what it needs after any turn up to that far.
TEST_F(ModelAtlas3DTest, KeepsTheShadowsOfModelsApart) {
    int checked = 0;
    for (int round = 0; round < 600; ++round) {
        Camera3D camera;
        camera.projection = Camera3D::Projection::Orthographic;
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), draw(0.0F, 6.0F)) * math::Quat::fromAxisAngle(math::Vec3::right(), -draw(0.0F, math::Math::kPi * 0.5F));
        const math::Vec3 sun = math::Vec3{draw(-1.0F, 1.0F), draw(-1.0F, -0.1F), draw(-1.0F, 1.0F)}.getNormalized();
        const std::optional<SunShift3D> shift = SunShift3D::find(camera, sun);
        if (!shift) {
            continue;
        }

        const ModelReach3D::Reach first{.radius = draw(0.1F, 2.0F), .bottom = draw(-1.0F, 0.0F), .top = draw(0.2F, 5.0F)};
        const ModelReach3D::Reach second{.radius = draw(0.1F, 2.0F), .bottom = draw(-1.0F, 0.0F), .top = draw(0.2F, 5.0F)};
        const SunShift3D::Room left = shift->measure(first, 1.0F);
        const SunShift3D::Room right = shift->measure(second, 1.0F);
        const bool beside = random() % 2 == 0;
        const math::Vec2 apart = beside ? math::Vec2{left.right - right.left, draw(left.bottom - right.top, left.top - right.bottom)} : math::Vec2{draw(left.left - right.right, left.right - right.left), left.top - right.bottom};
        const math::Vec3 origin = camera.getRight() * apart.x + camera.getUp() * apart.y + camera.getForward() * shift->getDepth(apart);
        ModelReach3D::Reach shrunk = second;
        shrunk.radius *= 0.999F;
        for (int sample = 0; sample < 200; ++sample) {
            ASSERT_FALSE(meets(drawRim({}, first), sun, origin, shrunk)) << "round " << round;
        }

        const math::Vec3 turned = (sun + math::Vec3{draw(-0.03F, 0.03F), draw(-0.03F, 0.03F), draw(-0.03F, 0.03F)}).getNormalized();
        const std::optional<SunShift3D> later = SunShift3D::find(camera, turned);
        EXPECT_TRUE(!later || shift->measure(first, 1.0F, 0.07F).contains(later->measure(first, 1.0F))) << "round " << round;
        ++checked;
    }

    EXPECT_GT(checked, 300);
}

} // namespace haylen::graphics3d
