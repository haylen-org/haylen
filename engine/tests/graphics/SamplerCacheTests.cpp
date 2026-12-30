#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

class SamplerCacheTest : public ::testing::Test {
  protected:
    SamplerCacheTest() {
        app.frames(2);
    }

    [[nodiscard]] int countSamplers() {
        std::vector<gpu::Device::Pool> pools;
        app.device().getGpu().readPools(pools);
        return std::ranges::find(pools, "samplers", &gpu::Device::Pool::name)->used;
    }

    [[nodiscard]] static Texture::Options makeOptions(int step) {
        return {.mipmaps = true, .minLod = static_cast<float>(step) * 0.01F};
    }

    test::EngineFixture app;
};

// A slider that changes how a texture samples makes the texture again for each value, more often than a device holds samplers.
TEST_F(SamplerCacheTest, LetsGoOfTheSamplerOfATextureWithTheTexture) {
    Device& graphics = app.engine().getGraphics();
    const int before = countSamplers();
    std::optional<Texture> shown;
    std::optional<Texture> twin;
    for (int step = 1; step <= gpu::NullDevice::kSamplerPoolSize + 40; ++step) {
        shown = graphics.createTexture(8, 8, math::Color::white(), makeOptions(step));
        app.frames(1);
    }

    EXPECT_EQ(app.engine().getError(), nullptr);
    twin = shown;
    shown.reset();
    app.frames(1);
    EXPECT_EQ(countSamplers(), before + 1);

    twin.reset();
    app.frames(1);
    EXPECT_EQ(countSamplers(), before);
}

// Draws ask for a sampler in every frame that needs it, so one that no frame asked for in a while goes.
TEST_F(SamplerCacheTest, KeepsTheSamplerOfADrawForAWhile) {
    Device& graphics = app.engine().getGraphics();
    const int before = countSamplers();
    const gpu::Device::Sampler first = graphics.getSampler(makeOptions(7));
    app.frames(2);
    EXPECT_EQ(graphics.getSampler(makeOptions(7)), first);
    EXPECT_EQ(countSamplers(), before + 1);

    app.frames(70);
    EXPECT_EQ(countSamplers(), before);
}

} // namespace haylen::graphics
