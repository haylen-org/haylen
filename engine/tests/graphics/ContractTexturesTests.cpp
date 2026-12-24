#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "PicturesPlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Plugins of every language make, change and read textures through `haylen.graphics.Textures` and `haylen.graphics.Readbacks`, such as the picture of a plugin of C, which the app draws as any other texture.
class ContractTexturesTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kGold = 0xFF20C0F0U;

    void SetUp() override {
        fixture.frames(1);
        picturesObject = fixture.engine().findObject(core::Names::intern(TEST_PICTURES_SERVICE));
    }

    [[nodiscard]] const TestPicturesTable& getPictures() const {
        return *static_cast<const TestPicturesTable*>(picturesObject.table);
    }

    // Paints a region of the picture with the plugin, whose failure fails the test.
    void paint(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height) {
        ASSERT_EQ(getPictures().paint(picturesObject.self, x, y, width, height, kGold, &ignored), HAYLEN_RESULT_OK);
    }

    static void ignore(void*, HaylenString, HaylenString) {}

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-pictures", .entry = &haylen_plugin_c_pictures}}}};
    HaylenObject picturesObject{};
    HaylenError ignored{.user = nullptr, .write = &ignore};
};

TEST_F(ContractTexturesTest, TheAppKeepsTheTextureOfAPluginWhoseHandleEnded) {
    const TexturesClient textures = fixture.engine().getClient<TexturesClient>();
    const HaylenHandle handle = getPictures().getTexture(picturesObject.self);
    const TexturesClient::Description description = textures.describe(handle);
    EXPECT_EQ(description.width, static_cast<std::uint32_t>(TEST_PICTURE_SIDE));
    EXPECT_EQ(description.format, gpu::PixelFormat::Rgba8);
    EXPECT_EQ(description.usage, TexturesClient::Usage::Dynamic);

    ASSERT_NO_FATAL_FAILURE(paint(1, 1, 2, 2));
    ASSERT_EQ(getPictures().read(picturesObject.self, &ignored), HAYLEN_RESULT_OK);
    EXPECT_TRUE(fixture.frameUntil([&] { return getPictures().getReads(picturesObject.self) == 1; }));

    // The app holds the texture itself, so the end of the owner in the plugin takes only the handle.
    const Texture kept = *static_cast<const Texture*>(textures.getInstance(handle).pointer);
    getPictures().retire(picturesObject.self);
    EXPECT_EQ(kept.getWidth(), TEST_PICTURE_SIDE);
    EXPECT_NE(kept.getResource()->getImage().id, 0U);
    try {
        static_cast<void>(textures.describe(handle));
        FAIL() << "The handle of an owner that ended still answers.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
        EXPECT_NE(std::string_view(error.what()).find("was released or its owner ended."), std::string_view::npos) << error.what();
    }
}

// The engine keeps no copy of what a dynamic texture showed, so its plugin hears that the pixels are gone and paints them again.
TEST_F(ContractTexturesTest, APluginFillsItsTextureAgainOnTheDeviceThatReplacesALostOne) {
    const TexturesClient textures = fixture.engine().getClient<TexturesClient>();
    const HaylenHandle handle = getPictures().getTexture(picturesObject.self);
    ASSERT_NO_FATAL_FAILURE(paint(0, 0, TEST_PICTURE_SIDE, TEST_PICTURE_SIDE));
    fixture.frames(1);

    dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu()).lose();
    EXPECT_TRUE(fixture.frameUntil([&] { return getPictures().getRestores(picturesObject.self) == 1; }));
    EXPECT_FALSE(textures.describe(handle).emptied);
    EXPECT_NE(textures.getGpuImage(handle), 0U);
}

} // namespace haylen::graphics
