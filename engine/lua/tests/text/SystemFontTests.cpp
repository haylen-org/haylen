#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "support/FontCollection.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::text {

// Lua loads the face of a collection that the option names.
TEST(FontCollectionTest, LoadsTheFaceOfACollection) {
    const std::vector<std::vector<std::uint8_t>> faces{test::FontCollection::read("crimson-text-regular.ttf"), test::FontCollection::read("mplus-1p-regular.ttf")};
    const std::vector<std::uint8_t> collection = test::FontCollection::build(faces);
    test::LuaFixture packaged({{"content/fonts/faces.ttc", std::string(collection.begin(), collection.end())}});
    packaged.runLua("assets = require('haylen.assets')");
    EXPECT_EQ(packaged.lua("return tostring(assets.font('fonts/faces.ttc', {face = 1}):hasGlyph('\u65E5')) .. ' ' .. tostring(assets.font('fonts/faces.ttc'):hasGlyph('\u65E5'))"), "true false");
    EXPECT_NE(packaged.lua("assets.font('fonts/faces.ttc', {face = 5})").find("no face 5"), std::string::npos);
}

// Lua names the faces that arrived, tells which families use the fonts of the system and makes families without them.
TEST(SystemFontTest, ReachesTheFontsOfTheSystemFromLua) {
    test::LuaFixture fixture;
    fixture.device().addSystemFont(U"日本語", (test::TestPaths::getData() / "fonts" / "mplus-1p-regular.ttf").string());
    fixture.runLua(R"(graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') family = graphics.newFontFamily({regular = graphics2d.defaultFont()}) alone = graphics.newFontFamily({regular = graphics2d.defaultFont(), systemFonts = false}))");
    EXPECT_EQ(fixture.lua("return tostring(family.systemFonts) .. ' ' .. tostring(alone.systemFonts) .. ' ' .. #graphics.systemFonts()"), "true false 0");
    EXPECT_EQ(fixture.lua("local font, bold, italic, waiting = family:resolve('日') return tostring(font == graphics2d.defaultFont()) .. ' ' .. tostring(waiting)"), "true true");
    const haylen::text::SystemFonts& fonts = *fixture.engine().getService<haylen::text::FontLibrary>().getSystemFonts();
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([&fonts] { return !fonts.isWaiting(); }));
    EXPECT_EQ(fixture.lua("local font, bold, italic, waiting = family:resolve('日') return tostring(font:hasGlyph('日')) .. ' ' .. tostring(waiting) .. ' ' .. #graphics.systemFonts()"), "true false 1");
    EXPECT_NE(fixture.lua("return graphics.systemFonts()[1]").find("mplus-1p-regular.ttf#0"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newFontFamily({regular = graphics2d.defaultFont(), systemFonts = 'yes'})").find("systemFonts"), std::string::npos);
}

} // namespace haylen::lua::text
