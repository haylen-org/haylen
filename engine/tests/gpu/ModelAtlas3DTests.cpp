#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "gpu/support/ViewCapture3D.hpp"
#include "haylen/3d/graphics/AtlasModel3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelAtlas3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Draws models into the pages of a model atlas on the device of each graphics API and reads the pages back.
class GpuModelAtlas3DTest : public test::Renderer3DFixture {
  protected:
    using Light = graphics::Device::TargetLight;

    [[nodiscard]] Graphics3DPlugin& getGraphics3D() {
        return fixture->engine().getService<Graphics3DPlugin>();
    }

    // A ball of the default material that turns no side of it alike to another through its place alone.
    [[nodiscard]] Model3D makeBall() {
        ModelData3D model;
        ModelData3D::Mesh& mesh = model.meshes.emplace_back();
        mesh.data = Primitives3D::sphere({.radius = 0.5F});
        mesh.materials = {std::nullopt};
        model.nodes.push_back({.name = "ball", .mesh = 0});
        model.scenes.push_back({.roots = {0}});
        return getGraphics3D().createModel(fixture->engine().getGraphics(), model);
    }

    // Plays frames until every model drew its picture.
    void waitForPictures(const std::vector<AtlasModel3D>& models, float side) {
        const auto drawn = [side](const AtlasModel3D& model) { return model.getSprite().source.width >= side; };
        EXPECT_TRUE(fixture->frameUntil([&models, &drawn] { return std::ranges::all_of(models, drawn); })) << "The atlas never drew its models.";
    }

    // Reads a texture with every channel as the texture holds it.
    [[nodiscard]] Light readTexture(const graphics::Texture& texture) {
        std::optional<Light> light;
        std::string failure;
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readTextureLight(texture, {}, [&](std::optional<Light> read, const std::string& error) {
            light = std::move(read);
            failure = error;
            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the texture never finished.";
        if (!light) {
            ADD_FAILURE() << failure;
            return {};
        }

        return std::move(*light);
    }

    // The channels of the pixels of an area, one row after the other.
    [[nodiscard]] static std::vector<float> cut(const Light& image, const math::Rect2D& area) {
        std::vector<float> values;
        for (int y = static_cast<int>(area.y); y < static_cast<int>(area.getBottom()); ++y) {
            const auto row = static_cast<std::ptrdiff_t>((y * image.width + static_cast<int>(area.x)) * 4);
            const auto first = image.values.begin() + row;
            values.insert(values.end(), first, first + static_cast<std::ptrdiff_t>(area.width) * 4);
        }

        return values;
    }

    // What a camera of its own sees of the model in the world of the atlas, over the area that its picture shows.
    [[nodiscard]] std::vector<float> drawAlone(const ModelAtlas3D& atlas, const AtlasModel3D& model) {
        const AtlasModel3D::Sprite sprite = model.getSprite();
        const float metersPerUnit = 1.0F / atlas.getOptions().unitsPerMeter;
        camera.projection = Camera3D::Projection::Orthographic;
        camera.orthographicSize = sprite.height * metersPerUnit;
        camera.position = model.getNode().getWorldPosition() + math::Vec3{0.0F, (sprite.pivotY - 0.5F) * camera.orthographicSize, 4.0F};
        camera.clearColor = math::Color::transparent();
        camera.colorFormat = std::nullopt;
        target = fixture->engine().getGraphics().createRenderTarget(static_cast<int>(sprite.source.width), static_cast<int>(sprite.source.height));
        test::ViewCapture3D::draw(*fixture, target, atlas.getRenderWorld(), camera, 1);
        return readTexture(target.getTexture()).values;
    }
};

// A model of an atlas looks in its cell as a view of its own draws it, and a model beside it that moves right onto its place in the world changes no pixel of the cell, while the cell that it left empties.
TEST_P(GpuModelAtlas3DTest, DrawsEachModelInsideItsOwnCellAlone) {
    const float pixelsPerUnit = fixture->engine().getFrameComposer().getViewport().getPixelsPerUnit().x;
    const std::shared_ptr<ModelAtlas3D> atlas = getGraphics3D().createModelAtlas(fixture->engine(), {.unitsPerMeter = 40.0F, .pitch = 0.0F, .resolution = 1.0F / pixelsPerUnit, .pageSize = 128, .samples = 1, .toneMapping = "none"});
    const Model3D ball = makeBall();
    const AtlasModel3D kept = ModelAtlas3D::addModel(atlas, ball, {});
    const AtlasModel3D moved = ModelAtlas3D::addModel(atlas, ball, {});
    waitForPictures({kept, moved}, 40.0F);
    ASSERT_EQ(kept.getTexture(), moved.getTexture());

    const Light before = readTexture(kept.getTexture());
    const std::vector<float> picture = cut(before, kept.getSprite().source);
    const std::vector<float> expected = drawAlone(*atlas, kept);
    ASSERT_EQ(picture.size(), expected.size());
    EXPECT_GT(std::ranges::count_if(picture, [](float value) { return value == 1.0F; }), 800) << "The ball shows opaque in its cell.";
    float largest = 0.0F;
    for (std::size_t index = 0; index < picture.size(); ++index) {
        largest = std::max(largest, std::abs(picture[index] - expected[index]));
    }

    EXPECT_LE(largest, 1.5F / 255.0F);

    const math::Vec3 apart = kept.getNode().getWorldPosition() - moved.getNode().getWorldPosition();
    moved.getNode().setPosition(apart);
    fixture->frames(2);
    const Light after = readTexture(kept.getTexture());
    EXPECT_EQ(cut(after, kept.getSprite().source), picture);
    EXPECT_TRUE(std::ranges::all_of(cut(after, moved.getSprite().source), [](float value) { return value == 0.0F; }));
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuModelAtlas3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuModelAtlas3DTest);

} // namespace haylen::graphics3d
