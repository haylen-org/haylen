#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/platform/Event.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics {

// Textures whose large levels load as the frames ask for them, each a KTX2 file of noise with every mip level.
class TextureStreamingTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kMegabyte = std::size_t{1024} * 1024;

    [[nodiscard]] static std::string makeFile(int side) {
        return test::TestFiles::toText(test::TestFiles::ktxTexture(side));
    }

    [[nodiscard]] static Texture load(test::EngineFixture& app, const std::string& path) {
        return app.engine().getAssets().load<Texture>("texture", path, core::Json{{"stream", true}});
    }

    // Plays frames that each show the textures whole, until the condition holds, and checks that no frame takes more memory than the budget.
    [[nodiscard]] static bool showUntil(test::EngineFixture& app, const std::vector<Texture>& shown, const std::function<bool()>& condition) {
        Device& device = app.engine().getGraphics();
        // clang-format off
        return app.frameUntil([&] {
            const Device::StreamingStats stats = device.getStreaming();
            EXPECT_LE(stats.bytes, stats.budget);
            if (condition()) {
                return true;
            }

            for (const Texture& texture : shown) {
                device.requestLevels(texture);
            }

            return false;
        });
        // clang-format on
    }
};

// The load of a texture of four megabytes reads and decodes its small levels alone, so it never holds the whole file or its largest level.
TEST_F(TextureStreamingTest, LoadsWithoutHoldingTheLargeLevels) {
    test::EngineFixture app({{"content/wall.ktx2", makeFile(1024)}});
    const test::AllocationTracker tracker;
    const Texture wall = load(app, "wall.ktx2");
    EXPECT_LT(tracker.getLargest(), kMegabyte / 8);
    EXPECT_EQ(wall.getWidth(), 1024);
    EXPECT_EQ(wall.getLoadedLevel(), 4);
}

// Two of three textures fit the budget, so the ones that the frames show take the room of the one that they no longer show, and a critical warning of the system takes every large level back at once.
TEST_F(TextureStreamingTest, GivesTheBudgetToTheTexturesThatTheFramesShow) {
    test::EngineFixture app({{"content/first.ktx2", makeFile(512)}, {"content/second.ktx2", makeFile(512)}, {"content/third.ktx2", makeFile(512)}});
    app.engine().getGraphics().setStreamingBudget(kMegabyte * 7 / 2);
    const Texture first = load(app, "first.ktx2");
    const Texture second = load(app, "second.ktx2");
    const Texture third = load(app, "third.ktx2");
    ASSERT_TRUE(showUntil(app, {first, second}, [&] { return first.getLoadedLevel() == 0 && second.getLoadedLevel() == 0; }));
    EXPECT_EQ(third.getLoadedLevel(), 3);

    EXPECT_EQ(app.engine().getGraphics().getStreaming().reduced, 0U);
    ASSERT_TRUE(showUntil(app, {second, third}, [&] { return third.getLoadedLevel() == 0; }));
    EXPECT_EQ(first.getLoadedLevel(), 3);
    EXPECT_EQ(second.getLoadedLevel(), 0);

    // The three at once need more than the budget holds, so one of them shows smaller levels than the frames ask for.
    ASSERT_TRUE(showUntil(app, {first, second, third}, [&] { return app.engine().getGraphics().getStreaming().reduced > 0; }));
    ASSERT_TRUE(showUntil(app, {second, third}, [&] { return third.getLoadedLevel() == 0 && second.getLoadedLevel() == 0; }));

    app.engine().handleEvent({.type = platform::Event::Type::LowMemory, .memoryLevel = platform::Event::MemoryLevel::Critical});
    EXPECT_EQ(second.getLoadedLevel(), 3);
    EXPECT_EQ(third.getLoadedLevel(), 3);
}

} // namespace haylen::graphics
