#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/IconsClient.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/Owners.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::text {

class IconsServiceTest : public ::testing::Test {
  protected:
    test::StudioFixture fixture;
};

// The icon is as tall as the text and as wide as the shape of the region that the plugin names, which is half of its image.
TEST_F(IconsServiceTest, ShowsTheIconOfAPluginInCWhileItsOwnerLasts) {
    core::Engine& engine = fixture.engine();
    RichText text("[icon=studio-badge]", {.family = engine.getService<FontLibrary>().getDefaultFamily(), .size = 20.0F}, engine.getService<TextPlugin>().getRegistry());
    ASSERT_EQ(text.getLayout().images.size(), 1U);
    EXPECT_EQ(text.getLayout().images[0].rect.getSize(), math::Vec2(40.0F, 20.0F));

    fixture.retire();
    EXPECT_THROW(static_cast<void>(text.getLayout()), std::invalid_argument);
}

// An icon takes a texture that the plugin made, which it keeps after the handle left, and one without a picture or with a released texture is refused.
TEST_F(IconsServiceTest, AnIconOfATextureKeepsIt) {
    core::Engine& engine = fixture.engine();
    const auto icons = engine.getClient<IconsClient>();
    const auto textures = engine.getClient<graphics::TexturesClient>();
    const HaylenHandle texture = textures.create(0, {.width = 6, .height = 3, .format = gpu::PixelFormat::Rgba8});
    icons.add("painted", {.texture = texture}, test::Owners::make(engine));
    textures.release(texture);

    const RichTextRegistry::Icon* icon = engine.getService<TextPlugin>().getRegistry()->findIcon("painted");
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(icon->texture.getWidth(), 6);
    EXPECT_THROW(icons.add("empty", {}, test::Owners::make(engine)), core::ContractError);
    EXPECT_THROW(icons.add("released", {.texture = texture}, test::Owners::make(engine)), core::ContractError);
}

} // namespace haylen::text
