#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

class ExternalTextureTest : public ::testing::Test {
  protected:
    // A frame of `width` by `height` opaque pixels whose bytes are all the seed.
    [[nodiscard]] static ExternalTexture::Frame makeFrame(int width, int height, std::uint8_t seed, double timestamp) {
        return {.pixels = std::vector<std::uint8_t>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U, seed), .width = width, .height = height, .timestamp = timestamp};
    }

    test::EngineFixture fixture;
};

// A producer that fills the frame it gets back reuses the storage of the older frames, so no frame allocates once the sizes settle.
TEST_F(ExternalTextureTest, HandsBackTheStorageOfAnOlderFrame) {
    ExternalTexture picture(0, 0);
    ExternalTexture::Frame first = makeFrame(2, 2, 1, 1.0);
    const std::uint8_t* firstPixels = first.pixels.data();
    picture.push(first);
    EXPECT_TRUE(first.pixels.empty()) << "The texture held no frame before, so it hands back empty storage.";

    ExternalTexture::Frame second = makeFrame(2, 2, 2, 2.0);
    picture.push(second);
    EXPECT_EQ(second.pixels.data(), firstPixels) << "The frame that the app never received comes back to the producer.";
    EXPECT_TRUE(picture.hasNewFrame());

    EXPECT_TRUE(picture.update(fixture.engine().getGraphics()));
    EXPECT_EQ(picture.getFrameCount(), 1U);
    EXPECT_EQ(picture.getTimestamp(), 2.0);
    EXPECT_FALSE(picture.hasNewFrame());

    ExternalTexture::Frame empty{.pixels = {}, .width = 0, .height = 2};
    EXPECT_THROW(picture.push(empty), std::invalid_argument);
    ExternalTexture::Frame truncated{.pixels = std::vector<std::uint8_t>(4, 0), .width = 2, .height = 2};
    EXPECT_THROW(picture.push(truncated), std::invalid_argument);
    EXPECT_THROW(ExternalTexture(-1, 0), std::invalid_argument);
}

// The graphics plugin uploads the textures of the engine at the start of a frame, once each, while an owner holds them.
TEST_F(ExternalTextureTest, UploadsEveryTextureOnceAFrameWhileAnOwnerHoldsIt) {
    ExternalTextures& textures = fixture.engine().getService<ExternalTextures>();
    const auto picture = std::make_shared<ExternalTexture>(0, 0);
    core::LifetimeSource scene;
    core::LifetimeSource menu;
    const core::Connection fromScene = textures.add(picture, scene.getLifetime());
    core::Connection fromMenu = textures.add(picture, menu.getLifetime());

    ExternalTexture::Frame frame = makeFrame(4, 2, 9, 0.5);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 1U);
    EXPECT_EQ(picture->getTexture(fixture.engine().getGraphics()).getWidth(), 4);

    // The texture stays while the menu holds it after the scene ended, and a blocked connection skips it.
    scene.end();
    frame = makeFrame(4, 2, 10, 1.0);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_FALSE(fromScene.isConnected());

    fromMenu.setBlocked(true);
    frame = makeFrame(4, 2, 11, 1.5);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_TRUE(picture->hasNewFrame());

    fromMenu.disconnect();
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_EQ(textures.size(), 0U);
}

} // namespace haylen::graphics
