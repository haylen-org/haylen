#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "PicturesPlugin.h"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics3d {

// The app draws the texture that a plugin of C paints as it draws its own, on the device of each graphics API.
class GpuContractPictures3DTest : public test::Renderer3DFixture {
  protected:
    static constexpr std::uint32_t kGold = 0xFF20C0F0U;
    static constexpr float kRounding = 2.0F / 255.0F;

    GpuContractPictures3DTest() {
        appPlugins = {{.id = "c-pictures", .entry = &haylen_plugin_c_pictures}};
    }

    // Paints the whole picture of the plugin and returns its texture.
    [[nodiscard]] graphics::Texture paintPicture() {
        const HaylenObject object = fixture->engine().findObject(core::Names::intern(TEST_PICTURES_SERVICE));
        const auto& pictures = *static_cast<const TestPicturesTable*>(object.table);
        EXPECT_EQ(pictures.paint(object.self, 0, 0, TEST_PICTURE_SIDE, TEST_PICTURE_SIDE, kGold, &error), HAYLEN_RESULT_OK);
        const auto textures = fixture->engine().getClient<graphics::TexturesClient>();
        return *static_cast<const graphics::Texture*>(textures.getInstance(pictures.getTexture(object.self)).pointer);
    }

    static void expectGold(const graphics::Image& image) {
        const math::Color gold = math::Color::fromRgba8(0xF0, 0xC0, 0x20);
        const math::Color drawn = image.getPixel(image.getWidth() / 2, image.getHeight() / 2);
        EXPECT_NEAR(drawn.r, gold.r, kRounding);
        EXPECT_NEAR(drawn.g, gold.g, kRounding);
        EXPECT_NEAR(drawn.b, gold.b, kRounding);
    }

    static void fail(void*, HaylenString message, HaylenString) {
        ADD_FAILURE() << std::string(message.data, message.size);
    }

    HaylenError error{.user = nullptr, .write = &fail};
};

TEST_P(GpuContractPictures3DTest, TheAppShowsTheTextureOfAPluginIn2DIn3DAndInAGui) {
    const graphics::Texture picture = paintPicture();
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .baseColorTexture = picture})}}));
    {
        SCOPED_TRACE("3D");
        expectGold(readScene(2));
    }

    // The scene that draws the 2D goes on drawing in the frames of the GUI, so its target lives as long as the test.
    const graphics::RenderTarget canvas = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
    {
        SCOPED_TRACE("2D");
        // clang-format off
        test::FrameRenderer::renderOnce(*fixture, [&canvas, &picture](core::Engine& engine) {
            graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            renderer.beginTarget(canvas, graphics2d::Camera2D{}, {.clear = math::Color::black()});
            renderer.draw({.texture = picture, .size = {32.0F, 32.0F}});
        });
        // clang-format on
        expectGold(readTarget(canvas));
    }

    {
        SCOPED_TRACE("GUI");
        ui::Ui& ui = fixture->engine().getService<ui::Ui>();
        const core::ScopedConnection named(ui.getImages().addTexture("@picture", picture));
        const std::shared_ptr<ui::Surface> panel = ui.createSurface({.width = kSize, .height = kSize, .clear = math::Color::black()});
        ui.mount(ui.createGui(core::Json::parse(R"({"kind": "image", "image": "@picture", "width": 64, "height": 64, "fit": "cover"})")), {.surface = panel.get()});
        fixture->frames(3);
        expectGold(readTarget(panel->getTarget()));
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuContractPictures3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuContractPictures3DTest);

} // namespace haylen::graphics3d
