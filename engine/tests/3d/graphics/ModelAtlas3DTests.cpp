#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "3d/graphics/CellShelves3D.hpp"
#include "3d/graphics/ModelReach3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Rect2D.hpp"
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

    test::EngineFixture fixture;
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
    std::mt19937 random(7);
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

} // namespace haylen::graphics3d
