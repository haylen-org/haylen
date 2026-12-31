#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "support/AllocationTracker.hpp"
#include "support/FontCollection.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::text {

// Draws text of a script that the default font lacks, on a host whose only font of the system holds it.
class ScriptTextTest : public ::testing::Test {
  protected:
    // Something that draws the letter `日`, as the statements that make it, which see the `fonts` of the case, and the statement of each frame.
    struct Case {
        std::string name;
        std::string make;
        std::string draw;
    };

    static std::map<std::string, std::string> packageFiles() {
        const std::vector<std::uint8_t> japanese = test::FontCollection::read("mplus-1p-regular.ttf");
        const std::string map = R"({"type": "map", "version": "1.10", "orientation": "orthogonal", "renderorder": "right-down", "infinite": false, "width": 4, "height": 4, "tilewidth": 16, "tileheight": 16, "nextlayerid": 2, "nextobjectid": 2, "tilesets": [], "layers": [{"type": "objectgroup", "id": 1, "name": "signs", "visible": true, "opacity": 1, "x": 0, "y": 0, "objects": [{"id": 1, "name": "sign", "type": "", "x": 4, "y": 4, "width": 60, "height": 30, "rotation": 0, "visible": true, "text": {"text": "日", "pixelsize": 16, "wrap": true}}]}]})";
        const std::vector<std::uint8_t> latin = test::FontCollection::read("crimson-text-regular.ttf");
        return {{"content/fonts/japanese.ttf", std::string(japanese.begin(), japanese.end())}, {"content/fonts/latin.ttf", std::string(latin.begin(), latin.end())}, {"content/maps/signs.tmj", map}};
    }

    // Plays a case for a few frames in an app of its own, once the statements of `before` ran.
    static std::unique_ptr<test::LuaFixture> play(const Case& tried, const std::string& before) {
        auto fixture = std::make_unique<test::LuaFixture>(packageFiles());
        fixture->device().addSystemFont(U"日本語", (test::TestPaths::getData() / "fonts" / "mplus-1p-regular.ttf").string());
        // clang-format off
        fixture->runLua(R"(
            assets = require('haylen.assets') graphics2d = require('haylen.graphics2d') graphics3d = require('haylen.graphics3d') nodes = require('haylen.nodes')
            scene = require('haylen.scene') text = require('haylen.text') tiled = require('haylen.tiled')
        )" + before + " " + tried.make + " scene.push({render = function() graphics2d.beginScreen() " + tried.draw + " end})");
        // clang-format on
        fixture->frames(3);
        EXPECT_EQ(fixture->engine().getError(), nullptr) << tried.name << ": " << fixture->engine().getError()->what();
        return fixture;
    }

    // Tells whether something of the app asked the system for a letter, whose answer arrived or is still to come.
    static bool asksTheSystem(test::LuaFixture& fixture) {
        const haylen::text::SystemFonts& fonts = *fixture.engine().getService<haylen::text::FontLibrary>().getSystemFonts();
        return fonts.isWaiting() || !fonts.getFaces().empty();
    }

    // Every place of 2D that draws or measures text without a font.
    static std::vector<Case> withoutFont() {
        return {
            {"drawText", "", "graphics2d.drawText(nil, '日', 10, 10)"}, {"drawTextOnPath", "path = graphics2d.newTextPath(graphics2d.newPath():moveTo(10, 50):lineTo(200, 50))", "graphics2d.drawTextOnPath(nil, '日', path)"}, {"measure", "", "text.measure(nil, '日')"}, {"layout", "", "graphics2d.drawText(text.layout(nil, '日'), 10, 10)"}, {"text2d", "tree = require('haylen.nodes2d').tree(nodes.newWorld()) tree:add({components = {text2d = {text = '日'}}})", "tree:draw()"}, {"newTileMapRenderer", "drawing = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/signs.tmj')))", "drawing:draw()"},
        };
    }
};

// Text without a font takes the family `default` in every place alike, so it asks the system for the letter that the default font lacks, and an app that adds a family of its own under that name gets the fallbacks of its family without a question to the system.
TEST_F(ScriptTextTest, DrawsTextWithoutAFontInTheFamilyDefault) {
    for (const Case& tried : withoutFont()) {
        std::unique_ptr<test::LuaFixture> played = play(tried, "");
        const haylen::text::SystemFonts& fonts = *played->engine().getService<haylen::text::FontLibrary>().getSystemFonts();
        EXPECT_TRUE(played->frameUntil([&fonts] { return !fonts.isWaiting(); })) << tried.name;
        EXPECT_EQ(played->device().getSystemFontLookups(), 1) << tried.name;

        // A process plays one app at a time, so the first app ends before the next one starts.
        played.reset();
        played = play(tried, "text.addFontFamily('default', text.newFontFamily({regular = text.defaultFont(), fallbacks = {assets.font('fonts/japanese.ttf')}}))");
        EXPECT_GT(played->engine().getAssets().load<std::shared_ptr<haylen::text::Font>>("font", "fonts/japanese.ttf")->getPageCount(), 0U) << tried.name;
        EXPECT_FALSE(asksTheSystem(*played)) << tried.name;
    }
}

// A `Font` that the app hands over draws only what it holds, in 2D and in 3D, while the path of a font in a component names a family as a theme does.
TEST_F(ScriptTextTest, DrawsAFontOfItsOwnWithoutTheFontsOfTheSystem) {
    const std::string tree2d = "tree = require('haylen.nodes2d').tree(nodes.newWorld()) label = tree:add({components = {text2d = {text = '日'}}}):component('text2d') ";
    const std::string tree3d = "world = nodes.newWorld() tree = require('haylen.nodes3d').tree(world) ";
    // clang-format off
    const std::vector<Case> alone{
        {"drawText", "", "graphics2d.drawText(text.defaultFont(), '日', 10, 10)"},
        {"layout", "", "graphics2d.drawText(text.layout(text.defaultFont(), '日'), 10, 10)"},
        {"text2d", "tree = require('haylen.nodes2d').tree(nodes.newWorld()) label = tree:add({components = {text2d = {text = 'A'}}}):component('text2d') graphics2d.setFont(label, text.defaultFont()) label:set('text', '日')", "tree:draw()"},
        {"text3d", tree3d + "label = tree:add({}):addComponent('text3d', {text = 'A'}) graphics3d.setFont(label, text.defaultFont()) label:set('text', '日')", ""},
        {"world:addText", tree3d + "graphics3d.renderWorld(world):addText({text = '日', font = text.defaultFont()})", ""},
    };
    // clang-format on
    for (const Case& tried : alone) {
        EXPECT_FALSE(asksTheSystem(*play(tried, ""))) << tried.name;
    }

    const Case family{"setFont", tree2d + "graphics2d.setFont(label, text.newFontFamily({regular = text.defaultFont()}))", "tree:draw()"};
    EXPECT_TRUE(asksTheSystem(*play(family, "")));
    const Case path{"font", "tree = require('haylen.nodes2d').tree(nodes.newWorld()) tree:add({components = {text2d = {text = '日', font = 'fonts/latin.ttf'}}})", "tree:draw()"};
    EXPECT_TRUE(asksTheSystem(*play(path, "")));
}

// The family looks each letter up once, so text that a script draws in every frame allocates nothing, neither Latin text nor Japanese once the font of the system arrived.
TEST_F(ScriptTextTest, DrawsEveryFrameWithoutAllocating) {
    const std::unique_ptr<test::LuaFixture> fixture = play({"drawText", "shown = ''", "if shown ~= '' then graphics2d.drawText(nil, shown, 10, 10) end"}, "");
    // clang-format off
    const auto measure = [&fixture](const std::string& shown) {
        fixture->runLua("shown = '" + shown + "'");
        fixture->frames(1);
        const haylen::text::SystemFonts& fonts = *fixture->engine().getService<haylen::text::FontLibrary>().getSystemFonts();
        EXPECT_TRUE(fixture->frameUntil([&fonts] { return !fonts.isWaiting(); }));
        fixture->frames(5);
        const test::AllocationTracker tracker;
        fixture->frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure("");
    EXPECT_EQ(measure("Score 12"), empty);
    EXPECT_EQ(measure("日本語"), empty);
    EXPECT_EQ(fixture->device().getSystemFontLookups(), 3);
}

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
    fixture.runLua(R"(graphics = require('haylen.graphics') text = require('haylen.text') family = text.newFontFamily({regular = text.defaultFont()}) alone = text.newFontFamily({regular = text.defaultFont(), systemFonts = false}))");
    EXPECT_EQ(fixture.lua("return tostring(family.systemFonts) .. ' ' .. tostring(alone.systemFonts) .. ' ' .. #text.systemFonts()"), "true false 0");
    EXPECT_EQ(fixture.lua("local face = family:resolve('日') return tostring(face.font == text.defaultFont()) .. ' ' .. tostring(face.loading) .. ' ' .. tostring(face.blank)"), "true true true");
    const haylen::text::SystemFonts& fonts = *fixture.engine().getService<haylen::text::FontLibrary>().getSystemFonts();
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([&fonts] { return !fonts.isWaiting(); }));
    EXPECT_EQ(fixture.lua("local face = family:resolve('日') return tostring(face.font:hasGlyph('日')) .. ' ' .. tostring(face.loading) .. ' ' .. tostring(face.blank) .. ' ' .. #text.systemFonts()"), "true false false 1");
    EXPECT_NE(fixture.lua("return text.systemFonts()[1]").find("mplus-1p-regular.ttf#0"), std::string::npos);
    EXPECT_NE(fixture.lua("text.newFontFamily({regular = text.defaultFont(), systemFonts = 'yes'})").find("systemFonts"), std::string::npos);
}

} // namespace haylen::lua::text
