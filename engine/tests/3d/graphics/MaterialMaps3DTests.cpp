#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The normals in the space of the mesh, the bump map and the displacement map of a material, and the passes that draw a surface whose vertices its displacement map moves.
class MaterialMaps3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        const graphics::Image image(2, 2);
        const std::array<const graphics::Image*, 2> images{&image, &image};
        layers = MapTexture3D::create(fixture.engine().getGraphics(), images);
        flat = fixture.engine().getGraphics().createTexture(image, {.colorSpace = graphics::Texture::ColorSpace::Linear});
        camera.position = {0.0F, 1.0F, 6.0F};
    }

    void renderEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] Mesh3D makeBox() {
        return Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    }

    [[nodiscard]] int countDraws() {
        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        return draws;
    }

    test::EngineFixture fixture;
    graphics::Texture layers;
    graphics::Texture flat;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

TEST_F(MaterialMaps3DTest, ChecksTheNormalsTheBumpsAndTheDisplacementOfAMaterial) {
    const Material3D object = Material3D::create({.normalTexture = flat, .normalSpace = Material3D::NormalSpace::Object});
    EXPECT_TRUE(object.hasExtensions());
    EXPECT_FALSE(object.hasExtendedAlpha());

    const Material3D displaced = Material3D::create({.displacementScale = 0.2F, .mapTexture = layers, .bumpMap = {.layer = 0}, .displacementMap = {.layer = 1, .transform = {.texCoord = 1}}});
    EXPECT_TRUE(displaced.isDisplaced());
    EXPECT_TRUE(Material3D::readsSecondCoordinates(displaced.getOptions()));
    EXPECT_FALSE(Material3D::create({.displacementScale = 0.0F, .mapTexture = layers, .displacementMap = {.layer = 1}}).isDisplaced()) << "A displacement of 0 meters moves nothing.";

    EXPECT_THROW(static_cast<void>(Material3D::create({.bumpScale = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.displacementBias = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.projection = Material3D::Projection::World, .normalSpace = Material3D::NormalSpace::Object})), std::invalid_argument);
}

// A displaced surface draws in the view, in the shadow maps, in the G-buffer, in the mask of its outline and in the transmittance of its shadows with variants that every one of those passes holds, whatever its model, its alpha and its light.
TEST_F(MaterialMaps3DTest, DrawsADisplacedSurfaceInEveryPass) {
    using Options = Material3D::Options;
    const std::array<Options, 6> surfaces{{
        {},
        {.model = Material3D::Model::Unlit},
        {.alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true},
        {.alphaMode = Material3D::AlphaMode::Blend},
        {.transmission = 0.8F, .thickness = 0.1F},
        {.normalTexture = flat, .normalSpace = Material3D::NormalSpace::Object},
    }};
    static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized(), .castsShadows = true}));
    camera.effects = {"ambientOcclusion"};
    renderEachFrame();
    for (std::size_t index = 0; index < surfaces.size(); ++index) {
        SCOPED_TRACE(index);
        Options options = surfaces[index];
        options.mapTexture = layers;
        options.displacementMap.layer = 1;
        const MeshInstance3D placed = world->add({.mesh = makeBox(), .materials = {Material3D::create(options)}, .outline = RenderWorld3D::Outline{}});
        fixture.frames(2);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        EXPECT_GE(countDraws(), 3) << "The surface draws in its view, in the shadow map of the sun and in the mask of its outline.";
        world->remove(placed);
    }
}

TEST_F(MaterialMaps3DTest, RefusesToDisplaceAMeshWithoutNormals) {
    MeshData3D triangle;
    triangle.positions = {{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    triangle.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {0.5F, 0.0F}};
    triangle.indices = {0, 1, 2};
    const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), triangle);
    static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create({.mapTexture = layers, .displacementMap = {.layer = 0}})}}));
    renderEachFrame();
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), "The displacement map of a material moves the vertices of the mesh it draws along their normals, which the mesh lacks. Give the mesh normals, or leave the displacement map out of the material.");
}

} // namespace haylen::graphics3d
