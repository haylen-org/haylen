#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include "3d/graphics/ShadowCache3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

class ShadowCache3DTest : public ::testing::Test {
  protected:
    static constexpr int kMaxImageSize = 8192;

    [[nodiscard]] std::size_t ask(std::uint32_t light, float texels, std::uint32_t face = 0, float share = 1.0F) {
        const std::optional<std::size_t> entry = cache.request({.world = &world, .light = light, .face = face}, face == 0 ? spot : point, 0, texels, share);
        EXPECT_TRUE(entry.has_value());
        return entry.value_or(0);
    }

    [[nodiscard]] const ShadowCache3D::Entry& placed(std::size_t requested) const {
        return cache.getEntries()[cache.getPlaced(requested)];
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    RenderWorld3D world;
    lighting3d::Light3D spot{.type = lighting3d::Light3D::Type::Spot, .castsShadows = true};
    lighting3d::Light3D point{.type = lighting3d::Light3D::Type::Point, .castsShadows = true};
    ShadowPlanner3D planner{device, {}, kMaxImageSize, true, true};
    ShadowCache3D cache{planner};
};

// A tile takes the power of 2 that holds the texels the views want, between the smallest side and the largest of its kind, and two views that ask for one tile share it at the larger of their wishes.
TEST_F(ShadowCache3DTest, GivesEachTileThePowerOf2ThatHoldsWhatTheViewsWant) {
    cache.begin(Quality3D::Shadows{});
    const std::size_t small = ask(0, 10.0F);
    const std::size_t middle = ask(1, 300.0F);
    const std::size_t shared = ask(2, 100.0F);
    EXPECT_EQ(ask(2, 200.0F), shared);
    const std::size_t huge = ask(3, 5000.0F);
    const std::size_t face = ask(4, 5000.0F, 1);
    cache.place();

    EXPECT_EQ(placed(small).size, planner.getMinTileSize());
    EXPECT_EQ(placed(middle).size, 512);
    EXPECT_EQ(placed(shared).size, 256);
    EXPECT_EQ(placed(huge).size, 1024);
    EXPECT_EQ(placed(face).size, 512);
    for (const ShadowCache3D::Entry& entry : cache.getEntries()) {
        ASSERT_TRUE(entry.pixels.has_value());
        EXPECT_EQ(entry.pixels->width, static_cast<float>(entry.size));
        EXPECT_TRUE(entry.isDirty());
    }
}

// A tile keeps its side and its place while the texels a view wants stay within 15 percent above it or half of it, and takes another side past that.
TEST_F(ShadowCache3DTest, KeepsTheSideOfATileWhileWhatTheViewsWantStaysNearIt) {
    cache.begin(Quality3D::Shadows{});
    static_cast<void>(ask(0, 256.0F));
    cache.place();
    const math::Rect2D first = *cache.getEntries()[0].pixels;

    for (const float texels : {290.0F, 120.0F, 256.0F}) {
        cache.begin(Quality3D::Shadows{});
        const std::size_t entry = ask(0, texels);
        cache.place();
        EXPECT_EQ(placed(entry).size, 256) << texels << " texels";
        EXPECT_EQ(*placed(entry).pixels, first) << texels << " texels";
    }

    cache.begin(Quality3D::Shadows{});
    const std::size_t grown = ask(0, 300.0F);
    cache.place();
    EXPECT_EQ(placed(grown).size, 512);
}

// While the renderer lowers the quality every tile that has texels to give halves, also one whose side would hold on to what it was, and it comes back whole. A view that keeps the whole quality keeps the tile whole for the others.
TEST_F(ShadowCache3DTest, HalvesTheTilesWhileTheViewsLeaveThemAPartOfTheirTexels) {
    struct Case {
        float share;
        bool shared;
        int size;
        int least;
    };

    for (const Case& given : {Case{1.0F, false, 256, 64}, {0.5F, false, 128, 64}, {0.5F, true, 256, 64}, {0.5F, false, 128, 64}, {1.0F, false, 256, 64}}) {
        cache.begin(Quality3D::Shadows{});
        const std::size_t entry = ask(0, 256.0F, 0, given.share);
        const std::size_t small = ask(1, 10.0F, 0, given.share);
        if (given.shared) {
            EXPECT_EQ(ask(0, 100.0F), entry);
        }

        cache.place();
        EXPECT_EQ(placed(entry).size, given.size) << given.share;
        EXPECT_EQ(placed(small).size, given.least) << given.share;
    }
}

// The tiles that no view asks for leave the atlas, and the entries that stay keep their tiles where `getPlaced` finds them.
TEST_F(ShadowCache3DTest, LetsGoOfTheTilesThatNoViewAsksFor) {
    cache.begin(Quality3D::Shadows{});
    static_cast<void>(ask(0, 256.0F));
    static_cast<void>(ask(1, 256.0F));
    static_cast<void>(ask(2, 256.0F));
    cache.place();
    const math::Rect2D third = *cache.getEntries()[2].pixels;

    cache.begin(Quality3D::Shadows{});
    const std::size_t kept = ask(2, 256.0F);
    cache.place();
    ASSERT_EQ(cache.getEntries().size(), 1U);
    EXPECT_EQ(placed(kept).key.light, 2U);
    EXPECT_EQ(*placed(kept).pixels, third);
}

// An atlas of another size starts empty, so every tile takes a place in it and draws again, and a light that names the texels of its shadow maps keeps them whatever the atlas takes.
TEST_F(ShadowCache3DTest, PlacesEveryTileAgainInAnAtlasOfAnotherSize) {
    const lighting3d::Light3D small{.type = lighting3d::Light3D::Type::Spot, .castsShadows = true, .shadowMapSize = 256};
    for (const int size : {1024, 2048, 512}) {
        planner.resize(size);
        cache.begin(Quality3D::Shadows{.mapSize = size});
        const std::size_t huge = ask(0, 5000.0F);
        const std::optional<std::size_t> own = cache.request({.world = &world, .light = 1}, small, 0, 5000.0F, 1.0F);
        ASSERT_TRUE(own.has_value());
        cache.place();
        EXPECT_EQ(placed(huge).size, size);
        EXPECT_EQ(placed(*own).size, 256) << "in an atlas of maps of " << size;
        for (const std::size_t entry : {huge, *own}) {
            ASSERT_TRUE(placed(entry).pixels.has_value());
            EXPECT_GE(placed(entry).pixels->x, planner.getLocalRegion().x);
            EXPECT_LE(placed(entry).pixels->x + placed(entry).pixels->width, static_cast<float>(planner.getAtlasWidth()));
            EXPECT_TRUE(placed(entry).isDirty()) << "in an atlas of maps of " << size;
            cache.markDrawn(cache.getPlaced(entry));
        }
    }
}

// While the tiles cover more than the region, the largest halve, and a frame asks for no more tiles than the region holds at the smallest side.
TEST_F(ShadowCache3DTest, HalvesTheLargestTilesWhileTheyDoNotFit) {
    cache.begin(Quality3D::Shadows{});
    for (std::uint32_t light = 0; light < 8; ++light) {
        static_cast<void>(ask(light, 5000.0F));
    }

    cache.place();
    int area = 0;
    for (const ShadowCache3D::Entry& entry : cache.getEntries()) {
        ASSERT_TRUE(entry.pixels.has_value());
        area += entry.size * entry.size;
    }

    const auto side = static_cast<int>(planner.getLocalRegion().width);
    EXPECT_LE(area, side * side);

    cache.begin(Quality3D::Shadows{});
    const int across = side / planner.getMinTileSize();
    for (int light = 0; light < across * across; ++light) {
        static_cast<void>(ask(static_cast<std::uint32_t>(light), 1.0F));
    }

    EXPECT_FALSE(cache.request({.world = &world, .light = 99999}, spot, 0, 1.0F, 1.0F).has_value());
}

} // namespace haylen::graphics3d
