#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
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
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"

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

    // A model of boxes of the default material, each a size around a middle.
    [[nodiscard]] Model3D makeBoxes(const std::vector<std::pair<math::Vec3, math::Vec3>>& boxes) {
        ModelData3D model;
        ModelData3D::Scene& scene = model.scenes.emplace_back();
        for (const auto& [size, middle] : boxes) {
            ModelData3D::Mesh& mesh = model.meshes.emplace_back();
            mesh.data = Primitives3D::box({.size = size});
            mesh.materials = {std::nullopt};
            scene.roots.push_back(model.nodes.size());
            model.nodes.push_back({.name = "box" + std::to_string(model.nodes.size()), .transform = {.position = middle}, .mesh = model.nodes.size()});
        }

        return getGraphics3D().createModel(fixture->engine().getGraphics(), model);
    }

    [[nodiscard]] std::shared_ptr<ModelAtlas3D> makeShadowAtlas(bool shadows) {
        const float pixelsPerUnit = fixture->engine().getFrameComposer().getViewport().getPixelsPerUnit().x;
        return getGraphics3D().createModelAtlas(fixture->engine(), {.unitsPerMeter = 40.0F, .resolution = 1.0F / pixelsPerUnit, .pageSize = 512, .shadows = shadows, .samples = 1, .toneMapping = "none"});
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
        fixture->engine().getGraphics().readTextureLight(texture, {}, [&](core::Result<Light> read) {
            if (read.isOk()) {
                light = std::move(read).getValue();
            } else {
                failure = read.getFailure().message;
            }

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

    // The four channels of a pixel of a picture as a text.
    [[nodiscard]] static std::string describe(const std::vector<float>& values, std::size_t pixel) {
        const std::size_t first = pixel * 4;
        return std::format("({:.4f}, {:.4f}, {:.4f}, {:.4f})", values[first], values[first + 1], values[first + 2], values[first + 3]);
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
    std::size_t place = 0;
    for (std::size_t index = 0; index < picture.size(); ++index) {
        const float difference = std::abs(picture[index] - expected[index]);
        if (difference > largest) {
            largest = difference;
            place = index / 4;
        }
    }

    const auto width = static_cast<std::size_t>(kept.getSprite().source.width);
    EXPECT_LE(largest, 1.5F / 255.0F) << "The largest difference lies at pixel " << place % width << ", " << place / width << " of the picture, which shows " << describe(picture, place) << " in the cell and " << describe(expected, place) << " alone.";

    const math::Vec3 apart = kept.getNode().getWorldPosition() - moved.getNode().getWorldPosition();
    moved.getNode().setPosition(apart);
    fixture->frames(2);
    const Light after = readTexture(kept.getTexture());
    EXPECT_EQ(cut(after, kept.getSprite().source), picture);
    EXPECT_TRUE(std::ranges::all_of(cut(after, moved.getSprite().source), [](float value) { return value == 0.0F; }));
}

// A table under the sun that an atlas starts with darkens its own foot, while a tower beside it, whose small picture hides how far its shadow falls, changes no byte of the picture of the table.
TEST_P(GpuModelAtlas3DTest, ShadesAModelByItselfAlone) {
    const Model3D table = makeBoxes({{{1.2F, 0.1F, 1.2F}, {0.0F, 0.05F, 0.0F}}, {{0.6F, 0.1F, 0.6F}, {0.0F, 0.8F, 0.0F}}});
    const Model3D tower = makeBoxes({{{0.4F, 4.0F, 0.4F}, {0.0F, 2.0F, 0.0F}}});
    const ModelAtlas3D::ModelOptions size{.width = 48.0F, .height = 48.0F};

    const std::shared_ptr<ModelAtlas3D> plain = makeShadowAtlas(false);
    const AtlasModel3D lit = ModelAtlas3D::addModel(plain, table, size);
    const std::shared_ptr<ModelAtlas3D> atlas = makeShadowAtlas(true);
    const AtlasModel3D shaded = ModelAtlas3D::addModel(atlas, table, size);
    const AtlasModel3D neighbor = ModelAtlas3D::addModel(atlas, tower, size);
    waitForPictures({lit, shaded, neighbor}, 48.0F);
    ASSERT_TRUE(atlas->isCastingShadows());
    ASSERT_EQ(shaded.getTexture(), neighbor.getTexture());

    const std::vector<float> bright = cut(readTexture(lit.getTexture()), lit.getSprite().source);
    const std::vector<float> beside = cut(readTexture(shaded.getTexture()), shaded.getSprite().source);
    ASSERT_EQ(bright.size(), beside.size());
    std::size_t darker = 0;
    for (std::size_t index = 0; index < bright.size(); ++index) {
        darker += bright[index] - beside[index] > 0.1F ? 1U : 0U;
    }

    EXPECT_GT(darker, 100U) << "The top of the table shades its foot.";

    // The light that changes draws every cell again, now without the shadow of the tower.
    nodes::Component mesh = neighbor.getNode().getChildren().front().findComponent(getGraphics3D().getMeshType());
    ASSERT_TRUE(mesh.isValid());
    mesh.set("castsShadows", core::Variant::fromBool(false));
    lighting3d::Light3D light = atlas->getRenderWorld()->getLight(atlas->getSun());
    const float intensity = light.intensity;
    for (const float step : {intensity * 0.5F, intensity}) {
        light.intensity = step;
        atlas->getRenderWorld()->setLight(atlas->getSun(), light);
        fixture->frames(2);
    }

    EXPECT_EQ(cut(readTexture(shaded.getTexture()), shaded.getSprite().source), beside);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuModelAtlas3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuModelAtlas3DTest);

} // namespace haylen::graphics3d
