#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/text/Typesetter.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "text/LayoutCache.hpp"

namespace haylen::text {

class LayoutCacheTest : public ::testing::Test {
  protected:
    const Style style{.size = 16.0F, .wrap = false};

    test::EngineFixture fixture;
    std::shared_ptr<Font> font = std::make_shared<TrueTypeFont>(fixture.engine().getGraphics(), test::FontCollection::read("lilita-one-regular.ttf"));
    LayoutCache cache{nullptr, font.get(), Typesetter::shareSegmenters(font->getTypesetter())};
};

// A log that grows in every frame is a new long text each time, and the layouts that nothing draws anymore leave, while the text that shows stays however long it is.
TEST_F(LayoutCacheTest, KeepsABoundedRoomForLongTextsThatChange) {
    std::string log(2000, 'a');
    for (int frame = 0; frame < 200; ++frame) {
        log += 'b';
        const std::shared_ptr<const Layout> shown = cache.layout(log, style);
        ASSERT_EQ(cache.layout(log, style), shown);
        ASSERT_LE(cache.getGlyphRoom(), LayoutCache::kMaxGlyphs);
    }

    const std::string book(LayoutCache::kMaxGlyphs + 1, 'a');
    const std::shared_ptr<const Layout> shown = cache.layout(book, style);
    EXPECT_EQ(cache.layout(book, style), shown);

    // The next text takes none of the room of the long one, so the labels of a screen all stay.
    std::vector<std::pair<std::string, std::shared_ptr<const Layout>>> labels;
    for (int index = 0; index < 400; ++index) {
        const std::string label = "Label " + std::to_string(index);
        labels.emplace_back(label, cache.layout(label, style));
    }

    for (const auto& [label, layout] : labels) {
        EXPECT_EQ(cache.layout(label, style), layout) << label;
    }

    EXPECT_LT(cache.getGlyphRoom(), LayoutCache::kMaxGlyphs / 4);
}

// A map with more names than the cache first holds shapes each of them once, and not all of them again in every frame, while texts that never come back leave the cache at its size.
TEST_F(LayoutCacheTest, HoldsEveryTextOfAScreenThatDrawsThemInEachFrame) {
    const std::size_t first = cache.getCapacity();
    for (std::size_t score = 0; score < first * 4; ++score) {
        static_cast<void>(cache.layout("Score " + std::to_string(score), style));
    }

    EXPECT_EQ(cache.getCapacity(), first);

    std::vector<std::shared_ptr<const Layout>> names(first * 3);
    std::size_t shaped = 0;
    for (int frame = 0; frame < 6; ++frame) {
        shaped = 0;
        for (std::size_t city = 0; city < names.size(); ++city) {
            std::shared_ptr<const Layout> drawn = cache.layout("City " + std::to_string(city), style);
            shaped += drawn != names[city] ? 1 : 0;
            names[city] = std::move(drawn);
        }
    }

    EXPECT_EQ(shaped, 0U);
}

} // namespace haylen::text
