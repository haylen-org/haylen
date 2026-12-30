#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics2d {

class Graphics2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> imageFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(16, 8, 0xFFFFFFFFU);
        return {{"content/images/hero.png", std::string(image.begin(), image.end())}};
    }

    void SetUp() override {
        fixture.runLua("graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') text = require('haylen.text') m = require('haylen.math') assets = require('haylen.assets') hero = assets.texture('images/hero.png')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs the Lua body inside a scene render callback for one frame and reports the first error.
    std::string render(const std::string& body) {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() " + body + " end) if not ok then renderError = message end end})");
        fixture.frames(1);
        return lua("return tostring(renderError)");
    }

    test::LuaFixture fixture{imageFiles()};
};

// The debug view of the canvases starts at none, takes the names of the views from scripts and from the console and refuses any other name.
TEST_F(Graphics2DTest, PicksADebugViewOfTheCanvases) {
    EXPECT_EQ(lua("local before = graphics2d.debugView() graphics2d.setDebugView('overdraw') return before .. ' ' .. graphics2d.debugView()"), "none overdraw");
    EXPECT_NE(lua("graphics2d.setDebugView('heat')").find("unknown value 'heat'"), std::string::npos);
    EXPECT_EQ(lua("require('haylen.debug').runCommand('debugView2d none') return graphics2d.debugView()"), "none");
}

TEST_F(Graphics2DTest, MeasuresTextWithFonts) {
    EXPECT_EQ(lua("local font = text.defaultFont() local w, h = font:measure('Hello', {size = 32}) return w > 0 and h == font:lineHeight(32)"), "true");
    EXPECT_EQ(lua("local font = text.defaultFont() local l = font:layout('Hi\\nyou', {size = 20}) local w, h = font:measure('Hi\\nyou', {size = 20}) return #l.quads .. ' ' .. l.lineCount .. ' ' .. tostring(l.size.x == w and l.size.y == h) .. ' ' .. tostring(l.quads[1].size.x > 0 and l.quads[1].source.width > 0 and l.quads[4].position.y > l.quads[1].position.y)"), "5 2 true true");
    EXPECT_EQ(lua("local font = text.defaultFont() return font:ascent(40) > 0 and font:ascent(40) < font:lineHeight(40) and font:ascent(40) == 2 * font:ascent(20)"), "true");

    // The capital H of the default font reaches 1456 of its 2048 units to the em above the baseline.
    EXPECT_EQ(lua("local font = text.defaultFont() return math.floor(font:capHeight(2048) + 0.5) .. ' ' .. tostring(font:capHeight(40) < font:ascent(40))"), "1456 true");
    EXPECT_EQ(lua("local w, h = text.measure(nil, 'Hello', {size = 32}) return w > 0 and h > 0"), "true");

    // The style table of `drawText` also works for `text.measure`, while a font only accepts the text style.
    EXPECT_EQ(lua("local w = text.measure(nil, 'Hello', {size = 32, layer = 2}) return w == text.measure(nil, 'Hello', {size = 32})"), "true");

    // A scaled draw covers the block measured with the same scale.
    EXPECT_EQ(lua("local w, h = text.measure(nil, 'Hello', {size = 32}) local sw, sh = text.measure(nil, 'Hello', {size = 32, scale = {2, 3}}) return tostring(sw == 2 * w and sh == 3 * h)"), "true");
    EXPECT_EQ(lua("local font = text.defaultFont() local w, h = font:measure('Hello', {size = 32}) local sw, sh = font:measure('Hello', {size = 32, scale = {2, 3}}) return tostring(sw == 2 * w and sh == 3 * h)"), "true");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hello', 0, 0, {size = 32, scale = {2, 0.5}, layer = 1})"), "nil");

    // The lines under and through plain text draw after its glyphs, one for each.
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Sale', 0, 0, {size = 32})"), "nil");
    const int bare = std::stoi(lua("return graphics2d.stats().instances"));
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Sale', 0, 0, {size = 32, underline = true, strike = true, rotation = 0.3})"), "nil");
    EXPECT_EQ(std::stoi(lua("return graphics2d.stats().instances")), bare + 2);
    EXPECT_EQ(render("local camera = graphics2d.newCamera() camera.zoom = {1.5, 1.5} graphics2d.beginWorld(camera) graphics2d.drawText(nil, 'Small', 0.3, 0.6, {size = 9, pixelSnap = true})"), "nil");
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hello', 0, 0, {scale = 'wide'})").find("The option \"scale\" of \"drawText\""), std::string::npos);
    EXPECT_NE(lua("text.defaultFont():measure('Hello', {layer = 2})").find("Unknown option \"layer\""), std::string::npos);
}

// A text path follows points, a path or a spline with its alignment, offset and distance, and plain and rich text draw along it with the style and the options of their straight draws.
TEST_F(Graphics2DTest, DrawsTextAlongTextPaths) {
    // clang-format off
    const std::string made = R"(
        local line = graphics2d.newTextPath({m.vec2(0, 0), m.vec2(30, 40)}, {alignment = 'center', offset = 2, distance = 3})
        local frame = line:frame(25)
        local circle = graphics2d.newPath():arc(0, 0, 10, 0, 2 * math.pi):close()
        local around = graphics2d.newTextPath(circle, {tolerance = 0.05})
        local curve = graphics2d.newTextPath(m.spline2d({{0, 0}, {100, 0}, {100, 100}}))
        line.distance = -1
        local square = graphics2d.newTextPath({m.vec2(0, 0), m.vec2(10, 0), m.vec2(10, 10)}, {closed = true})
        local spots = string.format('%d %.1f %.1f %.1f %.1f', #square.points, square.points[4].x, square:lineEnd(12), square:wrap(-2), line:textStart(10))
        return string.format('%.1f %s %s %.1f %.1f %.1f %.1f %.1f %s %s ', line.length, tostring(line.closed), line.alignment, line.offset, line.distance, frame.point.x, frame.point.y, frame.tangent.y, tostring(around.closed), tostring(curve.length > 100)) .. spots
    )";
    // clang-format on
    EXPECT_EQ(lua(made), "50.0 false center 2.0 -1.0 15.0 20.0 0.8 true true 4 0.0 20.0 32.1 22.0");
    EXPECT_EQ(render("local path = graphics2d.newTextPath({m.vec2(-100, 0), m.vec2(0, -60), m.vec2(100, 0)}, {alignment = 'center'}) graphics2d.beginScreen() graphics2d.drawTextOnPath(nil, 'Along', path, {size = 24, underline = true, layer = 1, colors = {{from = 0, to = 2, color = '#FFFF0000'}}}) graphics2d.drawTextOnPath(require('haylen.text').layout(nil, 'Laid', {size = 16}), path, {color = '#FF00FF00'}) graphics2d.drawRichTextOnPath('[b]Rich[/b] text', path, {size = 20, tint = '#FFFFFFFF'})"), "nil");
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawTextOnPath(nil, 'Turned', graphics2d.newTextPath({m.vec2(0, 0), m.vec2(10, 0)}), {rotation = 0.5})").find("Text on a path takes no anchor or rotation in its style, since the path places and turns it."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newTextPath({m.vec2(0, 0), m.vec2(10, 0)}, {tolerance = 1})").find("Unknown option \"tolerance\""), std::string::npos);
    EXPECT_NE(lua("graphics2d.newTextPath({m.vec2(1, 1), m.vec2(1, 1)})").find("A text path needs at least two different points"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newTextPath({m.vec2(0, 0), m.vec2(10, 0)}, {alignment = 'middle'})").find("unknown value 'middle'"), std::string::npos);
}

// Shapes take a kind, one radius for every corner or four, a rotation, a sweep, a fill, a texture, a border and a softness, and draw as one quad each, in one call for each texture.
TEST_F(Graphics2DTest, DrawsShapesWithTheirOptions) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginScreen()
        graphics2d.drawShape({10, 10, 120, 40}, {radius = 12, color = '#FF203040', borderWidth = 2, borderColor = '#FFFFFFFF', layer = 1})
        graphics2d.drawShape({10, 60, 120, 40}, {radius = {20, 0, 20, 0}, rotation = 0.4, softness = 6, color = '#80000000'})
        graphics2d.drawShape({10, 110, 60, 60}, {radius = 30, sweep = m.pi, color = '#FF00FF00'})
        graphics2d.drawShape({0, 0, 8, 8})
        graphics2d.drawShape({200, 10, 80, 40}, {kind = 'ellipse', borderWidth = 3, borderColor = '#FFFFFFFF'})
        graphics2d.drawEllipse(300, 100, 40, 20, '#FF4080FF')
        local picture = graphics.newTexture(graphics.newImage(4, 4, '#FFFF0000'))
        graphics2d.drawShape({300, 10, 64, 64}, {kind = 'ellipse', texture = picture, layer = 2})
        graphics2d.drawShape({400, 10, 64, 32}, {radius = 8, texture = picture, source = {0, 1, 4, 2}, layer = 2})
        graphics2d.drawPoints({10, 10, 20, 20, 30, 30}, {radius = 3, colors = {'#FFFF0000', '#FF00FF00', '#FF0000FF'}})
        graphics2d.drawPoints({10, 10, 20, 20, 30, 30}, {radius = 2, color = '#FFFFFFFF', count = 2})
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("local s = graphics2d.stats() return s.instances .. ' ' .. s.vertices .. ' ' .. s.drawCalls"), "13 0 3") << "The shape that shows a part of the picture draws apart from the one that shows all of it.";
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawPoints({0, 0, 1, 1}, {color = '#FFFFFFFF', colors = {'#FFFFFFFF', '#FFFFFFFF'}})").find("Points take either one \"color\" or \"colors\" for each point."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawPoints({0, 0, 1, 1}, {colors = {'#FFFFFFFF'}})").find("Points take one color for each of their 2 points."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawPoints({0, 0, 1, 1}, {count = 3})").find("The points draw 3 of the 2 they were given."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawPoints({0, 0, 1, 1}, {size = 3})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 8, 8}, {kind = 'oval'})").find("oval"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 8, 8}, {radius = {1, 2}})").find("The option \"radius\" of a shape takes one radius for every corner or four, from the top-left corner clockwise."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 8, 8}, {radius = -1})").find("A shape needs corner radii, a border width and a softness of zero or more."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 8, 8}, {radii = 1})").find("Unknown option \"radii\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawShape({0, 0, 8, 8}, {softness = 'soft'})").find("softness"), std::string::npos);
}

// Text with a visible shadow and an outline draws every glyph three times, the shadow and the outline under the fill, and turns as one block.
TEST_F(Graphics2DTest, DrawsTheShadowAndOutlineOfTextUnderItsFill) {
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 100, 100, {size = 24})"), "nil");
    const int plain = std::stoi(lua("return graphics2d.stats().sprites"));
    EXPECT_GT(plain, 0);
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 100, 100, {size = 24, rotation = 0.3, outlineWidth = 2, outlineColor = '#FF000000', shadowOffset = {3, 3}, shadowColor = '#80000000', shadowBlur = 2})"), "nil");
    EXPECT_EQ(std::stoi(lua("return graphics2d.stats().sprites")), 3 * plain);
}

// A text gradient takes its stops or colors from Lua, draws every glyph with the record of its gradient, which the statistics count once, and reports what is wrong with a table.
TEST_F(Graphics2DTest, FillsTextWithAGradient) {
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 100, 100, {size = 24})"), "nil");
    const int plain = std::stoi(lua("return graphics2d.stats().sprites"));
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 100, 100, {size = 24, gradient = {colors = {'#FFFFE9A0', '#FFC8861E'}}})"), "nil");
    EXPECT_EQ(std::stoi(lua("return graphics2d.stats().sprites")), plain);
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 100, 100, {gradient = {stops = {{0, '#FFFFFFFF'}, {0.4, '#FF808080'}, {1, '#FF000000'}}, angle = 0}})"), "nil");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {gradient = {colors = {'#FF000000', '#FF000000', '#FF000000', '#FF000000', '#FF000000'}}})").find("A text gradient holds at most 4 color stops."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {gradient = {kind = 'radial', colors = {'#FF000000'}}})").find("Unknown option \"kind\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {gradient = {angle = 1}})").find("A gradient takes its colors from either \"stops\" or \"colors\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {gradient = {stops = {{1, '#FF000000'}, {0, '#FFFFFFFF'}}}})").find("The stops of a gradient need offsets from 0 to 1 in increasing order."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {gradient = '#FF000000'})").find("A text gradient is a table with \"stops\" or \"colors\""), std::string::npos);
}

// Colors by range draw every glyph once in its own color, from text and from a layout alike, and a range that is no table or overlaps another says so.
TEST_F(Graphics2DTest, ColorsTheRangesOfAText) {
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'local x', 100, 100, {size = 24})"), "nil");
    const int plain = std::stoi(lua("return graphics2d.stats().sprites"));
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'local x', 100, 100, {size = 24, colors = {{from = 0, to = 5, color = '#FFC8861E'}, {from = 6, to = 7, color = '#FF4C9AF2'}}})"), "nil");
    EXPECT_EQ(std::stoi(lua("return graphics2d.stats().sprites")), plain);
    EXPECT_EQ(render("local laid = require('haylen.text').layout(nil, 'local x', {size = 24}) graphics2d.beginScreen() graphics2d.drawText(laid, 0, 0, {colors = {{from = 0, to = 5, color = '#FFC8861E'}}, layer = 1})"), "nil");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {colors = '#FF000000'})").find("The option \"colors\" of a text is a list of ranges"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {colors = {{from = 0, to = 2, colour = '#FF000000'}}})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'Hi', 0, 0, {colors = {{from = 0, to = 2}, {from = 1, to = 2}}})").find("The colors of a text are ranges"), std::string::npos);
}

TEST_F(Graphics2DTest, CreatesAndEditsSprites) {
    lua("sprite = graphics2d.newSprite(hero, {x = 10, y = 20, layer = 2, flipHorizontal = true, color = '#80FF0000', blend = 'additive'})");
    EXPECT_EQ(lua("return sprite.x .. ',' .. sprite.y .. ' ' .. sprite.layer .. ' ' .. tostring(sprite.flipHorizontal) .. ' ' .. tostring(sprite.flipVertical)"), "10.0,20.0 2 true false");
    EXPECT_EQ(lua("return sprite.blend .. ' ' .. sprite.color:toHex()"), "additive #80FF0000");
    EXPECT_EQ(lua("sprite.position = {5, 6} sprite.width = 32 sprite.scaleX = 2 sprite.pivotY = 1 sprite.rotation = 0.5 return sprite.position.x .. ' ' .. sprite.width .. ' ' .. sprite.scaleX .. ' ' .. sprite.pivotY"), "5.0 32.0 2.0 1.0");
    EXPECT_EQ(lua("sprite.source = {0, 0, 8, 8} sprite.flash = '#80FFFFFF' sprite.depth = 3 sprite.flipVertical = true sprite.flipHorizontal = false return sprite.source.width .. ' ' .. sprite.flash:toHex() .. ' ' .. sprite.depth .. ' ' .. tostring(sprite.flipHorizontal) .. tostring(sprite.flipVertical)"), "8.0 #80FFFFFF 3.0 falsetrue");
    EXPECT_EQ(lua("sprite.texture = graphics.whiteTexture() return sprite.texture == graphics.whiteTexture()"), "true");
    EXPECT_EQ(lua("local before = sprite.flipDiagonal sprite.flipDiagonal = true return tostring(before) .. ' ' .. tostring(sprite.flipDiagonal) .. ' ' .. tostring(graphics2d.newSprite(hero, {flipDiagonal = true}).flipDiagonal)"), "false true true");
    EXPECT_EQ(lua("local before = sprite.tilt sprite.tilt = 1 return before .. ' ' .. sprite.tilt .. ' ' .. graphics2d.newSprite(hero, {tilt = 0.5}).tilt"), "0.0 1.0 0.5");
    EXPECT_NE(lua("return graphics2d.newSprite(hero, {speed = 3})").find("Sprite2D\" has no writable property \"speed\""), std::string::npos);
    EXPECT_NE(lua("sprite.blend = 'burn'").find("error: "), std::string::npos);
    EXPECT_NE(lua("return graphics2d.newSprite('hero')").find("error: "), std::string::npos);
    EXPECT_EQ(lua("return graphics2d.newSprite(hero).width"), "0.0");
    EXPECT_NE(render("sprite:draw()").find("No canvas is active"), std::string::npos);
    EXPECT_EQ(render("graphics2d.beginScreen() sprite:draw()"), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().sprites"), "1");
}

TEST_F(Graphics2DTest, ListsTheTexturedQuadsAndTextOfTheOpenCanvas) {
    // clang-format off
    EXPECT_EQ(render(R"(
        graphics2d.beginScreen()
        graphics2d.drawRect({0, 0, 50, 50}, '#FFFFFFFF')
        graphics2d.newSprite(hero, {x = 10, y = 20, width = 32, height = 16}):draw() -- The sprite turns around its center.
        graphics2d.drawText(nil, 'Hi', 100, 200, {size = 40})
        drawn = graphics2d.drawn()
    )"), "nil");
    // clang-format on
    EXPECT_EQ(lua("return #drawn"), "2");
    EXPECT_EQ(lua("local sprite = drawn[1] return sprite.x .. ' ' .. sprite.y .. ' ' .. sprite.width .. ' ' .. sprite.height .. ' ' .. tostring(sprite.text) .. ' ' .. tostring(sprite.label ~= nil)"), "-6.0 12.0 32.0 16.0 false true");
    EXPECT_EQ(lua("local text = drawn[2] return tostring(text.text) .. ' ' .. tostring(text.x < 110 and text.y < 240 and text.width > 0 and text.height > 0) .. ' ' .. tostring(text.label)"), "true true nil");
    EXPECT_NE(render("graphics2d.drawn()").find("No canvas is active"), std::string::npos);
}

// The group that an overlay leaves open ends with its canvas, so the next canvas starts without one.
TEST_F(Graphics2DTest, EndsTheGroupsThatAnOverlayLeavesOpen) {
    lua("overlay = graphics2d.addCanvasOverlay(function(kind) if kind == 'world' then graphics2d.beginGroup({opacity = 0.5}) end end)");
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.beginScreen() graphics2d.endGroup()").find("The \"endGroup\" call has no matching \"beginGroup\"."), std::string::npos);
    lua("overlay:disconnect()");
}

// An overlay of a script draws in every canvas just before it closes, in the coordinates of the canvas, until its connection ends.
TEST_F(Graphics2DTest, DrawsOverlaysInEveryCanvasUntilTheirConnectionEnds) {
    lua("kinds = {} overlay = graphics2d.addCanvasOverlay(function(kind) if recording then kinds[#kinds + 1] = kind graphics2d.drawRect({0, 0, 4, 4}, '#FFFF0000') end end)");
    EXPECT_EQ(render("recording = true graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.beginScreen() graphics2d.beginScreen() recording = false"), "nil");
    EXPECT_EQ(lua("return table.concat(kinds, ' ')"), "world screen");

    lua("kinds = {} overlay:disconnect()");
    EXPECT_EQ(render("recording = true graphics2d.beginScreen() graphics2d.beginScreen() recording = false"), "nil");
    EXPECT_EQ(lua("return #kinds"), "0");
}

TEST_F(Graphics2DTest, DrawsBatchesAndStaticBatches) {
    lua("batch = graphics2d.newSpriteBatch(hero) batch:reserve(8)");
    EXPECT_EQ(lua("return batch:add({x = 1, y = 2}) .. batch:add({x = 3, y = 4, color = '#FFFFFF'}) .. batch.size"), "122");

    // A sprite without a size draws at the size of the texture, or of its source, like `graphics2d.draw`.
    EXPECT_EQ(lua("local s = batch:get(1) return s.x .. ' ' .. s.y .. ' ' .. s.width .. 'x' .. s.height .. ' ' .. s.pivotX .. ' ' .. s.color:toHex() .. ' ' .. tostring(s.flipHorizontal) .. ' ' .. tostring(s.source.width)"), "1.0 2.0 16.0x8.0 0.5 #FFFFFFFF false 0.0");
    EXPECT_EQ(lua("local index = batch:add({source = {0, 0, 4, 2}, flipVertical = true, rotation = 1, flash = '#80FFFFFF'}) local s = batch:get(index) batch:remove(index) return s.width .. 'x' .. s.height .. ' ' .. tostring(s.flipVertical) .. ' ' .. s.rotation .. ' ' .. s.flash:toHex()"), "4.0x2.0 true 1.0 #80FFFFFF");
    EXPECT_EQ(lua("local index = batch:add({flipDiagonal = true}) local diagonal = batch:get(index).flipDiagonal batch:remove(index) return tostring(diagonal) .. ' ' .. tostring(batch:get(1).flipDiagonal)"), "true false");
    EXPECT_EQ(lua("local index = batch:add({tilt = 1.5}) local tilt = batch:get(index).tilt batch:remove(index) return tilt .. ' ' .. batch:get(1).tilt"), "1.5 0.0");
    EXPECT_NE(lua("batch:get(9)").find("sprite index out of range"), std::string::npos);
    EXPECT_NE(lua("batch:reserve(-1)").find("expected a non-negative integer"), std::string::npos);
    EXPECT_NE(lua("batch:reserve(1 << 60)").find("A sprite batch holds at most 16777216 sprites."), std::string::npos);
    EXPECT_NE(lua("batch:resize(1 << 40)").find("A sprite batch holds at most 16777216 sprites."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawBatch({hero, hero, hero, hero, hero, hero, hero, hero, hero}, {})").find("A sprite batch draws from at most 8 textures."), std::string::npos);
    EXPECT_EQ(lua("batch:set(2, {x = 30}) batch:remove(1) return batch.size"), "1");
    EXPECT_NE(lua("batch:set(5, {x = 1})").find("sprite index out of range"), std::string::npos);
    EXPECT_NE(lua("batch:remove(0)").find("sprite index out of range"), std::string::npos);

    EXPECT_EQ(render("graphics2d.beginWorld(graphics2d.newCamera()) baked = batch:bake() batch:draw({layer = 1}) graphics2d.drawStatic(baked) graphics2d.drawStatic(baked, 40, -8, {layer = 2})"), "nil");
    EXPECT_EQ(lua("return baked.size .. ' ' .. baked.bounds.x .. ' ' .. tostring(baked.texture == hero)"), "1 22.0 true");
    EXPECT_EQ(lua("return graphics2d.stats().sprites"), "3");
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawStatic(baked, {layer = 2})").find("number expected"), std::string::npos);
    EXPECT_EQ(lua("batch:clear() return batch.size"), "0");

    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawBatch(hero, {{x = 0, y = 0}, {x = 20, y = 0, width = 4, height = 4, color = '#FF0000'}}, {layer = 2}) graphics2d.drawBatch(hero, {})"), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().sprites"), "2");
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawBatch(hero, {{x = 0, size = 3}})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawBatch(hero, {{x = 0}}, {layr = 1})").find("Unknown option \"layr\""), std::string::npos);
}

// Sprites, meshes and lights that the GPU writes draw from the records that the pack functions make, and each draw names the usage that its buffers lack.
TEST_F(Graphics2DTest, DrawsTheSpritesMeshesAndLightsOfBuffers) {
    // clang-format off
    lua(R"(
        local corners = graphics2d.packMeshVertex({x = 0, y = 0}) .. graphics2d.packMeshVertex({x = 20, y = 0, u = 1}) .. graphics2d.packMeshVertex({x = 0, y = 20, v = 1, color = '#FF0000'})
        light = graphics2d.packLight({x = 10, y = 10, radius = 40})
        sprites = {instances = graphics.newBuffer(graphics2d.packSprite(hero, {x = 10, y = 10}), {usage = {'vertex'}}), arguments = graphics.newBuffer(string.pack('<I4I4I4I4', 4, 1, 0, 0), {usage = {'indirect'}})}
        mesh = {vertices = graphics.newBuffer(corners, {usage = {'vertex'}}), indices = graphics.newBuffer(string.pack('<I4I4I4', 0, 1, 2), {usage = {'index'}}), arguments = graphics.newBuffer(string.pack('<I4I4I4I4I4', 3, 1, 0, 0, 0), {usage = {'indirect'}})}
        lights = {light = {radius = 40}, lights = graphics.newBuffer(light, {usage = {'vertex'}}), arguments = sprites.arguments}
    )");
    // clang-format on
    EXPECT_EQ(lua("return #graphics2d.packSprite(hero, {}) .. ' ' .. #graphics2d.packMeshVertex({}) .. ' ' .. #light"), "48 20 144");
    EXPECT_EQ(render("graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#333333'}) graphics2d.drawSpriteBuffer(hero, sprites, {layer = 1}) graphics2d.drawMeshBuffer(nil, mesh) graphics2d.drawLightBuffer(lights) pixel = graphics2d.pixelSize()"), "nil");
    EXPECT_EQ(lua("return tostring(pixel > 0)"), "true");
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawSpriteBuffer(hero, {instances = sprites.arguments, arguments = sprites.arguments})").find("The sprite records of a buffer draw lie in a buffer of the usage \"vertex\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawMeshBuffer(nil, {vertices = mesh.vertices, indices = mesh.indices, arguments = sprites.arguments})").find("The draw record of a buffer draw takes 20 bytes of its arguments"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawSpriteBuffer(hero, {instances = sprites.instances, arguments = sprites.arguments, offset = -4})").find("The \"offset\" of \"graphics2d.drawSpriteBuffer\" must not be negative."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawSpriteBuffer(hero, {instances = sprites.instances, arguments = sprites.arguments, count = 1})").find("Unknown option \"count\""), std::string::npos);
    EXPECT_NE(lua("graphics2d.packLight({type = 'directional'})").find("A light of a light buffer is a point or spot light without shadows"), std::string::npos);
}

TEST_F(Graphics2DTest, ControlsCameras) {
    lua("camera = graphics2d.newCamera()");
    EXPECT_EQ(lua("return camera.viewSize.x .. 'x' .. camera.viewSize.y .. ' ' .. camera.anchor .. ' ' .. camera.zoom.x"), "1920.0x1080.0 center 1.0");
    EXPECT_EQ(lua("local center = camera:viewTransform():apply({0, 0}) return center.x .. ',' .. center.y"), "960.0,540.0");
    EXPECT_EQ(lua("camera.x = 100 camera.y = 50 return camera.position.x .. ',' .. camera.position.y"), "100.0,50.0");
    EXPECT_EQ(lua("camera.zoom = {2, 2} camera.rotation = 0 local x, y = camera:worldToScreen(100, 50) return x .. ',' .. y"), "960.0,540.0");
    EXPECT_EQ(lua("local x, y = camera:screenToWorld(960, 540) return x .. ',' .. y"), "100.0,50.0");
    EXPECT_EQ(lua("return camera:visibleBounds().width"), "960.0");

    lua("camera:snapTo(300, 400)");
    EXPECT_EQ(lua("return camera.x .. ',' .. camera.y"), "300.0,400.0");
    lua("camera.limits = {0, 0, 1000, 1000} camera:clampToLimits() camera.pixelSnap = true");
    EXPECT_EQ(lua("return camera.x .. ',' .. camera.y"), "480.0,400.0");

    // A screen ray runs in the world from the middle of the view to the point under the screen point.
    EXPECT_EQ(lua("camera.pixelSnap = false camera.zoom = {2, 2} local ray = camera:screenRay(1060, 540) local reached = ray:endPoint() - ray.origin local ox, oy = camera:screenToWorld(960, 540) return tostring(ray.origin.x == ox and ray.origin.y == oy) .. ' ' .. reached.x .. ' ' .. reached.y"), "true 50.0 0.0");
    lua("camera.rotationMode = 'smooth' camera.rotationSmoothingSpeed = 3");
    lua("camera.maxZoom = 3 camera.minZoom = 0.5 camera.zoom = {10, 0.1}");
    EXPECT_EQ(lua("return camera.zoom.x .. ' ' .. camera.zoom.y .. ' ' .. camera.minZoom .. ' ' .. camera.maxZoom"), "3.0 0.5 0.5 3.0");
    EXPECT_NE(lua("camera.minZoom = 4").find("The smallest zoom must be above 0"), std::string::npos);
    EXPECT_NE(lua("camera.zoom = {0 / 0, 1}").find("The camera zoom must be a number."), std::string::npos);
    EXPECT_NE(lua("camera:zoomAt(0 / 0, 960, 540)").find("The camera zoom must be a number."), std::string::npos);
    lua("camera.zoom = {1, 1} camera:zoomAt(2, 960, 540) camera:resetSmoothing()");
    EXPECT_EQ(lua("return camera.zoom.x"), "2.0");
    lua("camera.offset = {5, 0} camera.anchor = 'topLeft' camera.rotationMode = 'upright' camera.viewport = {0, 0, 960, 540}");
    EXPECT_EQ(lua("return camera.offset.x .. ' ' .. camera.anchor .. ' ' .. camera.rotationMode .. ' ' .. camera.viewSize.x"), "5.0 topLeft upright 960.0");
    EXPECT_NE(lua("camera.anchor = 'middle'").find("unknown value 'middle'"), std::string::npos);

    lua("camera.anchor = 'center' camera.viewport = nil camera.maxShakeOffset = 10 camera.maxShakeAngle = 0.1 camera.traumaDecay = 1 camera.shakeFrequency = 30 camera.rotationMode = 'instant' camera:addTrauma(0.5)");
    EXPECT_EQ(lua("return camera.trauma .. ' ' .. tostring(camera:shakeOffset().x == 0) .. ' ' .. camera:renderRotation() .. ' ' .. camera.shakeFrequency"), "0.5 true 0.0 30.0");
    EXPECT_NE(lua("camera:shake(0.5, 0, 0)").find("The vector has no direction, because its length is zero."), std::string::npos);
    EXPECT_EQ(lua("return camera.trauma"), "0.5");
    lua("camera:update(0.25)");
    EXPECT_EQ(lua("return camera.trauma"), "0.25");
    EXPECT_EQ(lua("camera.pixelSnap = false local offset = camera:shakeOffset() local position = camera:renderPosition() return tostring(offset:length() > 0) .. ' ' .. tostring((position - camera.position - camera.offset - offset):length() < 1e-4) .. ' ' .. tostring(camera:renderRotation() ~= camera.rotation)"), "true true true");
    lua("camera.trauma = 0 camera:shake(1, 1, 0) camera:update(0.1)");
    EXPECT_EQ(lua("return tostring(camera:shakeOffset().y == 0 and camera:shakeOffset().x ~= 0)"), "true");
    EXPECT_NE(lua("camera.viewSize = {1, 1}").find("no writable property \"viewSize\""), std::string::npos);

    // Seconds that are not finite or go back never reach the view.
    for (const char* call : {"camera:update(0 / 0)", "camera:update(-1)"}) {
        EXPECT_NE(lua(call).find("A camera moves forward by a number of seconds that is finite and not negative."), std::string::npos) << call;
    }

    EXPECT_EQ(lua("return tostring(camera:renderRotation() == camera:renderRotation())"), "true");

    EXPECT_EQ(lua("local a, b = graphics2d.newCamera(), graphics2d.newCamera() b.position = {100, 0} b.zoom = {4, 4} local c = graphics2d.blendCameras(a, b, 0.5) return c.x .. ' ' .. c.zoom.x"), "50.0 2.0");
    EXPECT_EQ(render("graphics2d.beginWorld(camera) camera:debugDraw({layer = 5})"), "nil");
    EXPECT_GT(std::stoi(lua("return graphics2d.stats().vertices")), 0);
}

// The options of a new camera are the properties that a script writes, and the limits of the zoom come first in whatever order the table holds them.
TEST_F(Graphics2DTest, MakesCamerasWithOptions) {
    EXPECT_EQ(lua("local plain, empty = graphics2d.newCamera(), graphics2d.newCamera({}) return plain.zoom.x .. ' ' .. empty.zoom.x .. ' ' .. empty.anchor .. ' ' .. tostring(empty.limits)"), "1.0 1.0 center nil");
    EXPECT_EQ(lua("local camera = graphics2d.newCamera({position = {10, 20}, y = 30, zoom = {40, 40}, minZoom = 30, maxZoom = 50}) return camera.x .. ',' .. camera.y .. ' ' .. camera.zoom.x .. ' ' .. camera.minZoom .. '-' .. camera.maxZoom"), "10.0,30.0 40.0 30.0-50.0");
    EXPECT_EQ(lua("local camera = graphics2d.newCamera({minZoom = 0.01, maxZoom = 0.02}) return string.format('%.2f %.2f', camera.zoom.x, camera.minZoom)"), "0.02 0.01");
    EXPECT_EQ(lua("local camera = graphics2d.newCamera({offset = {1, 2}, anchor = 'topLeft', rotation = 0.5, rotationMode = 'smooth', viewport = {0, 0, 64, 32}, limits = {0, 0, 9, 9}, rotationSmoothingSpeed = 2, maxShakeOffset = 3, maxShakeAngle = 0.25, shakeFrequency = 4, traumaDecay = 0.5, trauma = 0.75, pixelSnap = true}) return table.concat({camera.offset.y, camera.anchor, camera.rotation, camera.rotationMode, camera.viewSize.x, camera.limits.width, camera.rotationSmoothingSpeed, camera.maxShakeOffset, camera.maxShakeAngle, camera.shakeFrequency, camera.traumaDecay, camera.trauma, tostring(camera.pixelSnap)}, ' ')"), "2.0 topLeft 0.5 smooth 64.0 9.0 2.0 3.0 0.25 4.0 0.5 0.75 true");

    EXPECT_NE(lua("graphics2d.newCamera({zom = {2, 2}})").find("Unknown option \"zom\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCamera({viewSize = {2, 2}})").find("Unknown option \"viewSize\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCamera({minZoom = 3, maxZoom = 2})").find("zoom must"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newCamera(2)").find("table expected"), std::string::npos);
}

TEST_F(Graphics2DTest, KeepsCamerasInStepWithTheVisibleArea) {
    lua("camera = graphics2d.newCamera() camera.limits = {0, 0, 4000, 1000}");
    fixture.device().resize({2400.0F, 1080.0F});
    fixture.frames(1);

    // The default expand scaling widens the visible area, and a camera made before the resize sees it too.
    EXPECT_EQ(lua("return camera.viewSize.x .. 'x' .. camera.viewSize.y .. ' ' .. camera:visibleBounds().width"), "2400.0x1080.0 2400.0");
    EXPECT_EQ(lua("camera.position = {0, 500} camera:clampToLimits() return camera.x"), "1200.0");
    EXPECT_EQ(lua("camera.position = {0, 0} local x = camera:worldToScreen(0, 0) local wx = camera:screenToWorld(-240, 0) return x .. ' ' .. wx"), "960.0 -1200.0");
    EXPECT_EQ(lua("graphics2d.newCameraRig('follow', camera):update(0, 500, 1) return camera.x"), "1200.0");
}

TEST_F(Graphics2DTest, SortsMasksOffsetsAndCapturesCanvases) {
    lua("sprite = graphics2d.newSprite(hero, {sortOffset = -8, sortId = 4, visibility = 2})");
    EXPECT_EQ(lua("return sprite.sortOffset .. ' ' .. sprite.sortId .. ' ' .. sprite.visibility"), "-8.0 4 2");

    // clang-format off
    const std::string body = R"(
        local camera = graphics2d.newCamera()
        target = graphics.newRenderTarget(64, 32)
        graphics.beginCapture(target, {clear = '#102030'})
        capturing = graphics.capturing()
        camera.zoom = {4, 4}
        graphics2d.beginWorld(camera, {sort = 'y', order = 2, visibilityMask = 1})
        unit = graphics2d.canvasUnitSize()
        graphics2d.draw(hero, 0, 40, {sortOffset = -30})
        graphics2d.draw(hero, 0, 20, {sortId = 2})
        sprite:draw()
        graphics2d.pushLayerOffset(3)
        graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFF', {visibility = 3})
        graphics2d.popLayerOffset()
        graphics.endCapture()
        graphics2d.beginScreen()
        graphics2d.drawImageBlend(target.texture, graphics.whiteTexture(), {0, 0, 64, 32}, {pattern = 'radial', progress = 0.25, center = {0.25, 0.75}, reversed = true, color = '#FF0000', layer = 1})
        graphics2d.drawImageBlend(target.texture, target.texture, {0, 0, 8, 8}, {pattern = 'pixelate', blockSize = 16, cellSize = 2, angle = 1})
        graphics2d.drawImageBlend(target.texture, hero, {0, 0, 8, 8})
        after = graphics.capturing()
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return tostring(capturing) .. ' ' .. tostring(after) .. ' ' .. graphics2d.stats().sprites"), "true false 3");
    EXPECT_EQ(lua("return unit"), "0.25");
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popLayerOffset()").find("The \"popLayerOffset\" call has no matching \"pushLayerOffset\""), std::string::npos);
    EXPECT_NE(render("graphics.endCapture()").find("The \"endCapture\" call has no matching \"beginCapture\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawImageBlend(hero, hero, {0, 0, 1, 1}, {pattern = 'swirl'})").find("unknown value 'swirl'"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawImageBlend(hero, hero, {0, 0, 1, 1}, {speed = 1})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen({order = 'first'})").find("The option \"order\""), std::string::npos);
}

TEST_F(Graphics2DTest, ReadsTheKindAndOptionsOfTheOpenCanvas) {
    // clang-format off
    const std::string body = R"(
        target = graphics.newRenderTarget(16, 16)
        graphics2d.beginTarget(target, graphics2d.newCamera(), {sort = 'y', order = 2, visibilityMask = 5, clear = '#FF0000'})
        local options = graphics2d.canvasOptions()
        first = string.format('%s %s %d %d %.1f %s %s %s %s', graphics2d.canvasKind(), options.sort, options.order, options.visibilityMask, options.clear.r, tostring(options.ambientLight), tostring(options.postProcess), tostring(options.highDynamicRange), options.toneMapping)
        graphics2d.beginWorld(graphics2d.newCamera(), {debugDrawings = false, highDynamicRange = true, toneMapping = 'aces', exposure = 1.5, postProcess = {saturation = 0.5, colorVision = 'protanopia'}})
        local world = graphics2d.canvasOptions()
        second = string.format('%s %s %s %s %.1f %.1f %.1f %s %d %s', graphics2d.canvasKind(), tostring(world.debugDrawings), tostring(world.highDynamicRange), world.toneMapping, world.exposure, world.whitePoint, world.postProcess.saturation, world.postProcess.colorVision, #world.postProcess.materials, tostring(world.postProcess.colorLut))
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return first"), "target y 2 5 1.0 nil nil false none");
    EXPECT_EQ(lua("return second"), "world false true aces 1.5 4.0 0.5 protanopia 0 nil");
    EXPECT_NE(render("graphics2d.beginScreen({highDynamicRange = true})").find("Screen canvases do not support lighting, post-processing, high dynamic range or tone mapping."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {highDynamicRange = true})").find("A canvas keeps high dynamic range and maps its tones only with lighting or post-processing, whose images hold them."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {postProcess = {}, toneMapping = 'filmic'})").find("unknown value 'filmic'"), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics2d.canvasKind) return message").find("No canvas is active"), std::string::npos);
}

TEST_F(Graphics2DTest, DrawsParallaxLayers) {
    lua("layer = graphics2d.newParallax(hero, {scrollScale = {0.5, 1}, repeatX = true, autoscroll = {10, 0}, color = '#80FFFFFF'}) camera = graphics2d.newCamera() camera.position = {200, 0}");
    EXPECT_EQ(lua("local x, y = layer:offset(camera) return x .. ',' .. y .. ' ' .. tostring(layer.repeatX) .. ' ' .. tostring(layer.repeatY) .. ' ' .. layer.scrollScale.x"), "100.0,0.0 true false 0.5");
    lua("layer:update(2) layer.limits = {0, 0, 100, 100} layer.position = {5, 0} layer.size = {32, 16} layer.repeatSize = {40, 16} layer.source = {0, 0, 8, 8}");
    EXPECT_EQ(lua("local x = layer:offset(camera) return x .. ' ' .. layer:scrolled().x .. ' ' .. layer.limits.width .. ' ' .. layer.size.x .. ' ' .. layer.repeatSize.x .. ' ' .. layer.source.width .. ' ' .. layer.color:toHex() .. ' ' .. layer.autoscroll.x"), "70.0 20.0 100.0 32.0 40.0 8.0 #80FFFFFF 10.0");
    EXPECT_EQ(render("graphics2d.beginWorld(camera) layer:draw(camera, {layer = -1})"), "nil");
    EXPECT_GT(std::stoi(lua("return graphics2d.stats().sprites")), 40);
    EXPECT_NE(lua("graphics2d.newParallax(hero, {speed = 1})").find("Parallax2D\" has no writable property \"speed\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(camera) layer.size = {0, 8} layer.repeatSize = {0, 0} layer:draw(camera)").find("A parallax layer needs a positive size to repeat."), std::string::npos);
}

TEST_F(Graphics2DTest, DrawsShapesTextMeshesAndLights) {
    fixture.device().resize({960.0F, 540.0F});
    // clang-format off
    const std::string body = R"(
        local camera = graphics2d.newCamera()
        graphics2d.beginWorld(camera, {ambientLight = '#202040', sort = 'depth', postProcess = {vignetteStrength = 0.4, saturation = 0.8}})
        graphics2d.draw(hero, 10, 10, {width = 32, height = 16, scaleX = 2, rotation = 0.3, flipVertical = true, layer = 3, depth = 4, blend = 'screen', source = {0, 0, 8, 8}})
        graphics2d.drawRect({0, 0, 10, 10}, '#FF0000')
        graphics2d.drawRectOutline({0, 0, 10, 10}, 2, {1, 1, 1, 1})
        graphics2d.drawLine(0, 0, 10, 10, 2, '#00FF00', {layer = 1})
        graphics2d.drawCircle(50, 50, 10, '#0000FF')
        graphics2d.drawRing(50, 50, 10, 2, '#0000FF')
        graphics2d.drawArc(50, 50, 10, 2, 0, m.pi, '#FFFFFF')
        graphics2d.drawShape({0, 0, 30, 10}, {radius = 5, color = '#FF0000', borderWidth = 1, borderColor = '#FFFFFF', layer = 2})
        graphics2d.drawPolygon({{0, 0}, {10, 0}, {5, 8}}, '#FFFFFF')
        graphics2d.drawPolyline({{0, 0}, {10, 0}, {5, 8}}, 1, '#FFFFFF', true)
        graphics2d.drawMesh(hero, {{x = 0, y = 0, u = 0, v = 0}, {x = 10, y = 0, u = 1, v = 0}, {x = 0, y = 10, u = 0, v = 1, color = '#FF0000'}}, {1, 2, 3})
        graphics2d.drawMesh(nil, {{x = 0, y = 0}, {x = 1, y = 0}, {x = 0, y = 1}}, {1, 2, 3}, {layer = 2})
        graphics2d.drawLight({x = 10, y = 10, radius = 64, color = '#FFAA00', intensity = 0.9})
        graphics2d.drawLight({x = 10, y = 10, texture = hero, rotation = 1, scaleX = 2, scaleY = 2})
        graphics2d.pushClip({0, 0, 50, 50})
        graphics2d.pushFade({0, 0, 50, 50}, {length = 10, top = 1, bottom = 0.5})
        graphics2d.drawText(nil, 'Hello', 5, 5, {size = 20, color = '#FFFFFF', align = 'center', outlineWidth = 1, maxWidth = 100})
        graphics2d.popFade()
        graphics2d.popClip()
        graphics2d.beginScreen()
        graphics2d.drawText(text.defaultFont(), 'UI', 0, 0)
        local target = graphics.newRenderTarget(32, 32)
        graphics2d.beginTarget(target, graphics2d.newCamera(), {clear = '#00000000'})
        graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFF')
        bounds = graphics2d.canvasBounds()
        graphics2d.pushClip({0, 0, 8, 8})
        graphics2d.pushTransform(require('haylen.math').transform2d({0, 0}, 0, {0.5, 0.5}))
        shown = graphics2d.drawBounds()
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("local s = graphics2d.stats() return s.canvases .. ' ' .. s.lights .. ' ' .. tostring(s.drawCalls > 0 and s.vertices > 0 and s.passes >= 3)"), "3 2 true");
    EXPECT_EQ(lua("return bounds.width"), "32.0");
    EXPECT_EQ(lua("return shown.x .. ' ' .. shown.width .. ' ' .. graphics2d.drawBounds().width"), "0.0 16.0 0.0");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawMesh(hero, {{x = 0, y = 0}}, {0})").find("mesh indices start at 1"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popClip()").find("The \"popClip\" call has no matching \"pushClip\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popFade()").find("The \"popFade\" call has no matching \"pushFade\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushFade({0, 0, 10, 10}, {length = 4, left = 2})").find("A fade needs a length of zero or more and strengths from 0 to 1."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushFade({0, 0, 10, 10}, {size = 4})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen({sort = 'random'})").find("random"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen({clear = '#000000'})").find("Screen canvases do not support a clear color."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {clear = '#000000'})").find("World canvases only support a clear color with lighting or post-processing."), std::string::npos);
    EXPECT_EQ(render("graphics2d.beginWorld(graphics2d.newCamera(), {clear = '#000000', postProcess = {}})"), "nil");
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#000000'}) graphics2d.drawLight({intensity = -1})").find("A light intensity must be zero or positive."), std::string::npos);
    EXPECT_EQ(lua("return graphics2d.lightTexture().width .. ' ' .. graphics2d.lightTexture().filter .. ' ' .. tostring(graphics2d.lightTexture() ~= graphics.whiteTexture())"), "128 linear true");
    EXPECT_NE(render("graphics2d.beginScreen({ambient = '#000000'})").find("Unknown option \"ambient\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#000000', postProcess = {vignete = 1}})").find("Unknown option \"vignete\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.draw(hero, 0, 0, {scale = 2})").find("Unknown option \"scale\""), std::string::npos);
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.draw(hero, 0, 0, {flipDiagonal = true, flipHorizontal = true})"), "nil");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.draw(hero, 0, 0, {tilt = 1.2}) graphics2d.drawBatch(hero, {{x = 4, tilt = 0.8}})"), "nil");
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawRect({0, 0, 1, 1}, '#FFFFFF', {layr = 1})").find("Unknown option \"layr\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'x', 0, 0, {colour = '#FFFFFF'})").find("Unknown option \"colour\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'x', 0, 0, {[1] = 'x'})").find("Option tables only accept string keys"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawText(nil, 'x', 0, 0, {align = 'justify'})").find("justify"), std::string::npos);
}

TEST_F(Graphics2DTest, BuildsNineSlices) {
    EXPECT_EQ(render("graphics2d.beginScreen() local slice = graphics2d.newNineSlice(hero, {source = {0, 0, 16, 8}, borders = {2, 2, 2, 2}, fill = 'tile'}) graphics2d.drawNineSlice(slice, {0, 0, 100, 40}, '#FFFFFF', {layer = 1, borderScale = 2})"), "nil");
    EXPECT_GT(std::stoi(lua("return graphics2d.stats().sprites")), 9);

    lua("slice = graphics2d.newNineSlice(hero, {borders = {1, 2, 3, 1}})");
    EXPECT_EQ(lua("local b = slice.borders return table.concat(b, ',') .. ' ' .. slice.fill .. ' ' .. tostring(slice.texture == hero) .. ' ' .. #slice.pieces .. ' ' .. slice.pieces[5].width .. ' ' .. tostring(slice.valid)"), "1.0,2.0,3.0,1.0 stretch true 9 12.0 true");
    lua("slice.fill = 'tile' slice.texture = graphics.whiteTexture() local pieces = slice.pieces pieces[1] = {0, 0, 5, 5} slice.pieces = pieces");
    EXPECT_EQ(lua("return slice.fill .. ' ' .. tostring(slice.texture == graphics.whiteTexture()) .. ' ' .. slice.borders[1] .. ' ' .. slice.pieces[1].width"), "tile true 5.0 5.0");
    EXPECT_NE(lua("slice.pieces = {{0, 0, 1, 1}}").find("a nine-slice needs exactly nine pieces"), std::string::npos);
    EXPECT_NE(lua("slice.fill = 'mirror'").find("unknown value 'mirror'"), std::string::npos);
    EXPECT_NE(lua("slice.borders = {}").find("no writable property \"borders\""), std::string::npos);

    lua("pieces = {} for i = 1, 9 do pieces[i] = {0, 0, 2, 2} end");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawNineSlice(graphics2d.newNineSlice(hero, {pieces = pieces}), {0, 0, 10, 10})"), "nil");
    EXPECT_NE(lua("return graphics2d.newNineSlice(hero, {pieces = {{0, 0, 1, 1}}})").find("a nine-slice needs exactly nine pieces"), std::string::npos);
    EXPECT_NE(lua("return graphics2d.newNineSlice(hero, {borders = {1, 2}})").find("borders need left, top, right and bottom"), std::string::npos);
    EXPECT_NE(lua("return graphics2d.newNineSlice(hero, {borders = {1, 1, 1, 1}, fill = 'mirror'})").find("unknown value 'mirror'"), std::string::npos);
    EXPECT_NE(lua("return graphics2d.newNineSlice(hero, {source = {0, 0, 8, 8}, borders = {5, 1, 5, 1}})").find("The borders of a nine-slice must fit inside its source rectangle"), std::string::npos);

    lua("frame = graphics2d.newNineSlice(hero, {source = {0, 0, 12, 12}, borders = {4, 4, 4, 4}})");
    EXPECT_EQ(lua("local patches = frame:layout({10, 20, 40, 30}, 2) local center = patches[5] return #patches .. ' ' .. center.area.x .. ' ' .. center.area.width .. ' ' .. center.source.x .. ' ' .. center.source.width"), "9 18.0 24.0 4.0 4.0");
    EXPECT_EQ(lua("return #frame:layout({0, 0, 0, 30})"), "0");
    EXPECT_NE(lua("return frame:layout({0, 0, 10, 10}, -1)").find("A nine-slice border scale must be positive."), std::string::npos);
}

TEST_F(Graphics2DTest, LightsShadowsNormalMapsAndMetaballs) {
    // clang-format off
    const std::string body = R"(
        local lighting2d = require('haylen.lighting2d')
        local lamp = lighting2d.newLight({x = 20, y = 20, radius = 120, intensity = 2, castsShadows = true, shadowFilter = 'pcf13'})
        graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#FF101010'})
        graphics2d.draw(hero, 0, 0, {normalMap = hero, specular = 0.5, shininess = 40, lightMask = 3, layer = 2})
        graphics2d.drawRect({0, 0, 10, 10}, '#FF0000', {unshaded = true})
        graphics2d.drawText(nil, 'Glow', 0, 0, {emission = 1.5})
        graphics2d.drawOccluder(lighting2d.newOccluder({points = {40, 0, 40, 40, 50, 40}}))
        graphics2d.drawOccluder({points = {{0, 60}, {30, 60}}, closed = false, cull = 'clockwise'})
        graphics2d.drawLight(lamp)
        graphics2d.drawLight({type = 'directional', rotation = 1, blend = 'mix', layerMin = 1})
        graphics2d.drawMetaballs({0, 0, 10, 0, 20, 5}, 8, {color = '#FF2080FF', outlineColor = '#FFFFFFFF', outlineWidth = 0.1, threshold = 0.4, layer = 1})
        local sprite = graphics2d.newSprite(hero, {normalMap = hero, specular = 0.25, emission = 0.5, lightMask = 2, unshaded = true, shininess = 20})
        sprite:draw()
        spriteState = tostring(sprite.normalMap == hero) .. ' ' .. sprite.specular .. ' ' .. sprite.lightMask .. ' ' .. tostring(sprite.unshaded) .. ' ' .. sprite.shininess
        sprite.normalMap = nil
        spriteState = spriteState .. ' ' .. tostring(sprite.normalMap) .. ' ' .. tostring(sprite.material)
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("local s = graphics2d.stats() return s.lights .. ' ' .. s.occluders .. ' ' .. s.shadows .. ' ' .. tostring(graphics2d.hdrLighting())"), "2 2 1 true");
    EXPECT_EQ(lua("return spriteState"), "true 0.25 2 true 20.0 nil nil");

    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera()) graphics2d.drawOccluder({points = {0, 0, 1, 1}, closed = false})").find("Occluders can only be drawn in a lit canvas"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawMetaballs({0, 0, 1}, 4)").find("two numbers per point"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawMetaballs({0, 0}, 4, {threshold = 2})").find("A metaball threshold must be between 0 and 1."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawMetaballs({0, 0}, 4, {size = 2})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.draw(hero, 0, 0, {lightMask = 256})").find("integer out of range"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {postProcess = {materials = {1}}})").find("haylen.Material2D expected"), std::string::npos);
}

// Frames that light, shadow, post-process, capture, blend, write changing text and UI and run scene transitions reuse or release every GPU object they need.
TEST_F(Graphics2DTest, KeepsGpuPoolsSteadyAcrossFrames) {
    // clang-format off
    lua(R"(
        local lighting2d = require('haylen.lighting2d')
        local scene = require('haylen.scene')
        local ui = require('haylen.ui')
        local lamp = lighting2d.newLight({x = 20, y = 20, radius = 120, castsShadows = true})
        local occluder = lighting2d.newOccluder({points = {40, 0, 40, 40, 50, 40}})
        local capture = graphics.newRenderTarget(64, 32)
        local target = graphics.newRenderTarget(32, 32)
        local rich = text.newRichText('[color=#FF0000]Hello[/color] world', {size = 16})
        local camera = graphics2d.newCamera()
        local hud = ui.mount(ui.column{ui.label{id = 'frame', text = ''}, ui.button{text = 'Play'}})
        local frame = 0
        local stages = {}
        for index = 1, 2 do
            stages[index] = {
                update = function()
                    frame = frame + 1
                    hud:set('frame', {text = 'Frame ' .. frame})
                    if frame % 40 == 0 then
                        scene.replace(stages[3 - index], {duration = 0.1, effect = index == 1 and 'pageTurn' or 'crossFade'})
                    end
                end,
                render = function()
                    graphics.beginCapture(capture, {clear = '#000000', everyFrame = true})
                    graphics2d.beginWorld(camera, {ambientLight = '#202040', postProcess = {vignetteStrength = 0.4}})
                    graphics2d.draw(hero, 0, 0, {normalMap = hero})
                    graphics2d.drawOccluder(occluder)
                    graphics2d.drawLight(lamp)
                    graphics2d.drawText(nil, 'Frame ' .. frame, 0, 0, {size = 12 + frame % 5})
                    graphics2d.drawMetaballs({0, 0, 10, 0}, 8)
                    graphics.endCapture()
                    graphics2d.beginTarget(target, camera, {clear = '#00000000'})
                    graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFF')
                    graphics2d.beginScreen()
                    graphics2d.drawRichText(rich, 0, 0)
                    graphics2d.drawImageBlend(capture.texture, target.texture, {0, 0, 64, 32}, {pattern = 'radial', progress = 0.5})
                end,
            }
        end
        scene.clear()
        scene.push(stages[1])
    )");
    // clang-format on

    // Both measures fall at the same point between two transitions, after every transition kind ran once.
    fixture.frames(90);
    std::vector<haylen::graphics::Device::Pool> warm;
    fixture.engine().getGraphics().readPools(warm);
    fixture.frames(240);
    std::vector<haylen::graphics::Device::Pool> later;
    fixture.engine().getGraphics().readPools(later);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    ASSERT_EQ(warm.size(), later.size());

    for (std::size_t index = 0; index < warm.size(); ++index) {
        EXPECT_EQ(warm[index].used, later[index].used) << warm[index].name;
    }
}

TEST_F(Graphics2DTest, DrawsStrokesAndKeptMeshes) {
    // clang-format off
    const std::string body = R"(
        local collections = require('haylen.collections')
        graphics2d.beginScreen()
        graphics2d.drawStroke({0, 0, 100, 0, 100, 100}, {width = 8, join = 'round', cap = 'square', color = '#FF8000', layer = 2})
        local points = collections.newFloatBuffer(6)
        points:set(1, {0, 0, 50, 20, 100, 0})
        graphics2d.drawStroke(points, {widths = {2, 10, 2}, colors = {'#FF0000', '#00FF00', '#0000FF'}, texture = hero, textureMode = 'tile', dashes = {12, 6}, dashOffset = 3, miterLimit = 2, join = 'bevel'})
        graphics2d.drawStroke({0, 0, 10, 0, 10, 10, 0, 10}, {closed = true})
        graphics2d.drawStroke(points, {count = 2, widths = {1, 4}})
        graphics2d.drawStroke(m.spline2d({{0, 0}, {40, 80}, {120, -20}, {160, 40}}, {kind = 'bezier'}), {width = 6, cap = 'round', dashes = {10, 5}})
        graphics2d.drawStroke(m.spline2d({{0, 0}, {50, 0}, {50, 50}}, {closed = true}), {width = 2})
        grid = graphics2d.newGridMesh(hero, 4, 2, {x = 10, y = 10, width = 64, height = 32, source = {0, 0, 8, 8}})
        rest = collections.newFloatBuffer(grid.vertexCount * 2)
        grid:readPositions(rest)
        bent = collections.newFloatBuffer(#rest)
        for index = 1, #rest, 2 do
            bent[index] = rest[index]
            bent[index + 1] = rest[index + 1] + rest[index] * 0.5
        end
        grid:setPositions(bent)
        grid:draw(100, 50, {layer = 1, rotation = 0.25, scaleX = 2, scaleY = 2})
        triangle = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 10, y = 0, u = 1}, {x = 0, y = 10, v = 1, color = '#FF0000'}}, {1, 2, 3})
        triangle:setVertex(2, {x = 20})
        triangle:draw()
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return grid.vertexCount .. ' ' .. grid.indexCount .. ' ' .. grid.bounds.width .. ' ' .. tostring(grid.texture == hero) .. ' ' .. rest[3] .. ' ' .. bent[4]"), "15 48 64.0 true 26.0 23.0");
    EXPECT_EQ(lua("local v = triangle:vertex(2) local w = triangle:vertex(3) return v.x .. ' ' .. v.u .. ' ' .. w.color:toHex() .. ' ' .. tostring(triangle.texture)"), "20.0 1.0 #FFFF0000 nil");
    EXPECT_EQ(lua("triangle.texture = hero triangle:setIndices({3, 2, 1}) return tostring(triangle.texture == hero) .. ' ' .. triangle.indexCount"), "true 3");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0})").find("A stroke needs at least two points."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1, 1}, {count = 3})").find("The stroke draws 3 points of the 2 it was given."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1})").find("The points are x and y pairs, and 3 numbers leave one alone."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 'x', 1})").find("The points are a list of numbers, and entry 3 is not a number."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1, 1}, {join = 'sharp'})").find("join"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke(m.spline2d({{0, 0}, {1, 1}}), {count = 2})").find("A stroke along a spline draws the whole curve, without \"count\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke(m.spline2d({{0, 0}, {1, 1}}), {widths = {1, 2}})").find("A stroke along a spline takes one width and one color, without widths or colors for each point."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1, 1}, {thickness = 2})").find("Unknown option \"thickness\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1, 1}, {widths = {1}})").find("A stroke has one width for each of its 2 points, or none."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawStroke({0, 0, 1, 1}, {dashes = {0}})").find("A dash pattern needs lengths of zero or more that add up to more than zero, and a finite offset."), std::string::npos);
    EXPECT_NE(lua("grid:setPositions({1, 2}, 16)").find("The positions of a mesh come in x and y pairs for the vertices it has, 15, from the first one given."), std::string::npos);
    EXPECT_NE(lua("grid:setPositions({1, 2}, -1)").find("vertices count from 1"), std::string::npos);
    EXPECT_NE(lua("triangle:vertex(4)").find("the mesh has no such vertex"), std::string::npos);
    EXPECT_NE(lua("triangle:setIndices({1, 2})").find("A mesh lists its triangles as three indices each, and 2 is not a multiple of three."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newGridMesh(nil, 0, 1)").find("A grid mesh needs at least one column and one row and at most 1048576 cells."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newGridMesh(nil, 1, 1, {depth = 1})").find("Unknown option \"depth\"."), std::string::npos);
}

// Two glass draws over a world canvas: the screen draws into its image, and each glass shrinks what lies behind it to the size where its blur spans four texels, while the second glass shares the end of the pass of the first, since nothing drawn since then reaches what it reads, and one pass writes what lies behind both.
TEST_F(Graphics2DTest, DrawsGlassOverWhatLiesBehindIt) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginWorld(graphics2d.newCamera())
        graphics2d.drawRect({-100, -100, 200, 200}, '#FF3060A0')
        graphics2d.beginScreen()
        graphics2d.drawGlass({100, 100, 300, 80}, {blur = 20, saturation = 1.4, brightness = 1.1, tint = '#40FFFFFF', rim = 0.6, rimWidth = 3, refraction = 8, radius = 24, borderWidth = 1, borderColor = '#80FFFFFF', layer = 2})
        graphics2d.drawGlass({100, 300, 120, 120}, {kind = 'ellipse', rotation = 0.3, color = '#C0FFFFFF'})
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().passes"), "14");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {texture = hero})").find("Unknown option \"texture\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {frost = 1})").find("Unknown option \"frost\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {rim = 2})").find("A glass needs a rim from 0 to 1."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {blur = -1})").find("A glass needs a blur, a saturation, a brightness, a rim width and a refraction of zero or more."), std::string::npos);
}

// The option `blur` of a filter, a glass and the post-processing takes a radius or a table whose stops give it along a line, out from a center or by the red of a texture.
TEST_F(Graphics2DTest, BlursProgressively) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginWorld(graphics2d.newCamera(), {postProcess = {blur = {kind = 'radial', reach = 0.7, stops = {{0.4, 0}, {1, 12}}}}})
        graphics2d.drawRect({-100, -100, 200, 200}, '#FF3060A0')
        graphics2d.beginGroup({filter = {{blur = {from = {0, 0}, to = {0, 1}, edge = 'bounded', area = {0, 0, 40, 40}, stops = {{0, 0}, {1, 8}}}}}})
        graphics2d.drawRect({0, 0, 20, 20}, '#FF0000')
        graphics2d.endGroup()
        graphics2d.beginScreen()
        graphics2d.drawGlass({10, 10, 100, 40}, {blur = {kind = 'map', image = hero, stops = {{0, 0}, {1, 20}}}})
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");

    const auto fails = [this](const std::string& blur) { return render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {blur = " + blur + "})"); };
    EXPECT_NE(fails("{stops = {}}").find("The option \"stops\" of a blur takes from 1 to 8 stops."), std::string::npos);
    EXPECT_NE(fails("{kind = 'map', stops = {{0, 4}}}").find("needs a texture in \"image\""), std::string::npos);
    EXPECT_NE(fails("{speed = 1, stops = {{0, 4}}}").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(fails("{from = {0, 0}, to = {0, 0}, stops = {{0, 4}}}").find("A linear blur needs two different points"), std::string::npos);
}

// A filter folds its functions in their order, and a mask cuts a group by a gradient or a texture over its area.
TEST_F(Graphics2DTest, DrawsGroupsWithFiltersAndMasks) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginWorld(graphics2d.newCamera())
        graphics2d.drawRect({-100, -100, 200, 200}, '#FF3060A0')
        graphics2d.beginGroup({filter = {{brightness = 1.2}, {saturate = 0.5}, {hueRotate = 0.4}, {blur = 4}, {dropShadow = {x = 2, y = 4, blur = 6, color = '#66000000'}}}, mask = {area = {0, 0, 40, 40}, gradient = {angle = math.pi / 2, colors = {'#FFFFFFFF', '#00FFFFFF'}}}, layer = 1})
        graphics2d.drawRect({0, 0, 20, 20}, '#FF0000')
        graphics2d.drawCircle(20, 20, 10, '#00FF00')
        graphics2d.endGroup()
        graphics2d.beginGroup({filter = {{colorMatrix = {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0}}, {sepia = 0.5}}, mask = {area = {0, 0, 20, 20}, image = hero, mode = 'outside'}, blend = 'overlay', layer = 2})
        graphics2d.drawRect({0, 0, 20, 20}, '#FF0000')
        graphics2d.endGroup()
        graphics2d.beginScreen()
        graphics2d.drawGlass({10, 10, 100, 40}, {radius = 8, filter = {{blur = 12}, {grayscale = 0.5}, {contrast = 1.2}}})
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");

    const auto fails = [this](const std::string& options) { return render("graphics2d.beginScreen() graphics2d.beginGroup(" + options + ")"); };
    EXPECT_NE(fails("{filter = {blur = 4}}").find("The option \"filter\" takes a list of filter functions, such as {{blur = 4}, {saturate = 0.5}}."), std::string::npos);
    EXPECT_NE(fails("{filter = {{glow = 1}}}").find("Item 1 of the option \"filter\" names the unknown filter function \"glow\"."), std::string::npos);
    EXPECT_NE(fails("{filter = {{blur = 1, sepia = 1}}}").find("Item 1 of the option \"filter\" must name one filter function, and it names more."), std::string::npos);
    EXPECT_NE(fails("{filter = {{blur = -1}}}").find("The filter function \"blur\" needs an amount of zero or more."), std::string::npos);
    EXPECT_NE(fails("{filter = {{invert = 2}}}").find("The filter function \"invert\" needs an amount of zero or more, up to 1."), std::string::npos);
    EXPECT_NE(fails("{filter = {{dropShadow = {y = 1}}, {dropShadow = {y = 2}}}}").find("A filter takes one drop shadow."), std::string::npos);
    EXPECT_NE(fails("{filter = {{dropShadow = {spread = 1}}}}").find("Unknown option \"spread\"."), std::string::npos);
    EXPECT_NE(fails("{filter = {{colorMatrix = {1, 2}}}}").find("The filter function \"colorMatrix\" takes a list of 20 numbers"), std::string::npos);
    EXPECT_NE(fails("{mask = 5}").find("The option \"mask\" of a group takes a table"), std::string::npos);
    EXPECT_NE(fails("{mask = {area = {0, 0, 4, 4}}}").find("The mask of a group needs a gradient or an image, and only one of them."), std::string::npos);
    EXPECT_NE(fails("{mask = {area = {0, 0, 4, 4}, image = hero, edge = 1}}").find("Unknown option \"edge\"."), std::string::npos);

    const std::string glass = render("graphics2d.beginScreen() graphics2d.drawGlass({0, 0, 8, 8}, {filter = {{dropShadow = {y = 2}}}})");
    EXPECT_NE(glass.find("The option \"filter\" of a glass takes no drop shadow, since a glass shows what lies behind it."), std::string::npos);
}

TEST_F(Graphics2DTest, DrawsGroupsAndMasks) {
    // clang-format off
    const std::string body = R"(
        graphics2d.beginWorld(graphics2d.newCamera())
        graphics2d.beginGroup({opacity = 0.5, dither = 2, layer = 2})
        graphics2d.drawRect({0, 0, 20, 20}, '#FF0000')
        graphics2d.pushMask(function()
            graphics2d.drawCircle(10, 10, 8, '#FFFFFF')
            graphics2d.draw(hero, 10, 10)
        end, {mode = 'outside', dither = 4, layer = 1})
        graphics2d.drawRect({0, 0, 20, 20}, '#00FF00')
        graphics2d.popMask()
        graphics2d.endGroup()
        graphics2d.pushMask(function() graphics2d.drawCircle(0, 0, 4, '#FFFFFF') end)
        graphics2d.drawImageBlend(hero, hero, {0, 0, 16, 8}, {pattern = 'mask', progress = 1, reversed = true})
        graphics2d.popMask()
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().canvases"), "6");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.endGroup()").find("The \"endGroup\" call has no matching \"beginGroup\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popMask()").find("The \"popMask\" call has no matching \"pushMask\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.beginGroup({alpha = 1})").find("Unknown option \"alpha\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.beginGroup({opacity = 3})").find("A group needs an opacity from 0 to 1."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.beginGroup({dither = -2})").find("A group needs a dither of zero or more."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushMask(function() end, {dither = -2})").find("A mask needs a dither of zero or more."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushMask(function() end, {mode = 'around'})").find("around"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushMask(5)").find("function expected"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushMask(function() error('Shape failed.') end)").find("Shape failed."), std::string::npos);

    // A shape function that fails ends its mask, so what the app draws after it catches the error is no longer the shape of a mask.
    // clang-format off
    EXPECT_EQ(render(R"(
        graphics2d.beginScreen()
        local ok, message = pcall(graphics2d.pushMask, function()
            graphics2d.draw(hero, 1, 1)
            error('Shape failed.', 0)
        end)
        graphics2d.draw(hero, 5, 5)
        local drawn = graphics2d.drawn()
        local popped = pcall(graphics2d.popMask)
        error(tostring(ok) .. ' ' .. message .. ' ' .. #drawn .. ' ' .. tostring(drawn[#drawn].x) .. ' ' .. tostring(popped), 0)
    )"), "false Shape failed. 1 -3.0 false");

    // The error of a shape function that began a group is the one that the app sees, and the group ends with the mask.
    EXPECT_EQ(render(R"(
        graphics2d.beginScreen()
        local ok, message = pcall(graphics2d.pushMask, function()
            graphics2d.beginGroup({opacity = 0})
            error('Shape failed.', 0)
        end)
        local _, left = pcall(graphics2d.pushMask, function() graphics2d.beginGroup({}) end)
        graphics2d.draw(hero, 5, 5)
        error(tostring(ok) .. ' ' .. message .. ' ' .. left .. ' ' .. #graphics2d.drawn() .. ' ' .. tostring(pcall(graphics2d.endGroup)), 0)
    )"), "false Shape failed. The function that draws the shape of a mask must stay in its canvas and end every group and mask that it begins. 1 false");

    // A shape function cannot yield, and the coroutine that tried ends the mask when it closes.
    EXPECT_EQ(render(R"(
        graphics2d.beginScreen()
        local co = coroutine.create(function() graphics2d.pushMask(function() coroutine.yield() end) end)
        local resumed, reason = coroutine.resume(co)
        coroutine.close(co)
        graphics2d.draw(hero, 5, 5)
        error(tostring(resumed) .. ' ' .. reason .. ' ' .. #graphics2d.drawn(), 0)
    )"), "false attempt to yield across a C-call boundary 1");
    // clang-format on

    // Groups take every blend mode, and the modes that mix with what lies below take a group.
    // clang-format off
    EXPECT_EQ(render(R"(
        graphics2d.beginScreen()
        graphics2d.drawRect({0, 0, 40, 40}, '#FF808080')
        for _, blend in ipairs({'additive', 'multiply', 'screen', 'overlay', 'darken', 'lighten', 'colorDodge', 'colorBurn', 'hardLight', 'softLight', 'difference', 'exclusion'}) do
            graphics2d.beginGroup({blend = blend, opacity = 0.8})
            graphics2d.drawRect({10, 10, 40, 40}, '#FF3080F0')
            graphics2d.endGroup()
        end
    )"), "nil");
    // clang-format on
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFFFF', {blend = 'difference'})").find("The blend mode \"difference\" mixes with what lies below, which only groups do. Draw inside \"beginGroup\" with that blend instead."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFFFF', {blend = 'dodge'})").find("dodge"), std::string::npos);
}

TEST_F(Graphics2DTest, ScrollsPixelCanvases) {
    // clang-format off
    fixture.runLua(R"(
        camera = graphics2d.newCamera()
        pixels = graphics2d.newPixelCanvas(160, 90, {smooth = true})
        camera.x, camera.y = 0.5, 0.25
        require('haylen.scene').push({render = function()
            pixels:begin(camera, {clear = '#FF000000'})
            graphics2d.drawRect({0, 0, 8, 8}, '#FFFFFF')
            graphics2d.beginScreen()
            pixels:draw(0, 0, 640, 360, {layer = 1})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(lua("local x, y = pixels:fraction() return pixels.width .. 'x' .. pixels.height .. ' ' .. pixels.texture.width .. ' ' .. x .. ' ' .. y"), "160x90 162 -0.5 0.25");

    EXPECT_NE(lua("graphics2d.newPixelCanvas(0, 90)").find("A pixel canvas needs a width and a height of one pixel or more."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newPixelCanvas(2147483647, 90)").find("A pixel canvas has at most"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newPixelCanvas(4294967312, 90)").find("integer out of range"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newPixelCanvas(10, 10, {crisp = true})").find("Unknown option \"crisp\"."), std::string::npos);
}

TEST_F(Graphics2DTest, PlacesTintsAndClipsDraws) {
    // clang-format off
    const std::string body = R"(
        local laid = require('haylen.text').layout(nil, 'Placed', {size = 20})
        graphics2d.beginScreen()
        graphics2d.pushTransform(m.transform2d({100, 50}, 0.5, {2, 2}))
        graphics2d.pushTint('#FF8040FF')
        graphics2d.pushClip({0, 0, 60, 30}, 8)
        graphics2d.drawRect({0, 0, 100, 100}, '#FFFFFFFF')
        graphics2d.drawText(laid, 4, 4, {color = '#FF000000', outlineWidth = 1, layer = 2})
        graphics2d.popClip()
        graphics2d.popTint()
        graphics2d.popTransform()
        graphics2d.pushClip({0, 0, 60, 30})
        graphics2d.drawText(laid, 4, 4)
        graphics2d.popClip()
    )";
    // clang-format on
    EXPECT_EQ(render(body), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().canvases"), "3");

    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popTransform()").find("The \"popTransform\" call has no matching \"pushTransform\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.popTint()").find("The \"popTint\" call has no matching \"pushTint\"."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushClip({0, 0, 10, 10}, -2)").find("A clip needs a corner radius of zero or more."), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.pushTransform({1, 2})").find("haylen.Transform2D"), std::string::npos);
    EXPECT_NE(render("graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#000000'}) graphics2d.pushTransform(m.transform2dFromTranslation({4, 4})) graphics2d.drawLight({x = 0, y = 0, radius = 4})").find("Lights take the coordinates of the canvas."), std::string::npos);
    EXPECT_NE(render("graphics2d.pushTransform(m.transform2dFromTranslation({4, 4}))").find("No canvas is active."), std::string::npos);
}

// A frame that draws through every draw function and method of the module what the frame before it drew allocates nothing, whatever lists of points, outlines, vertices, sprites, colors and fields its tables hold.
TEST_F(Graphics2DTest, DrawsEveryKindOfDrawWithoutAllocating) {
    // clang-format off
    lua(R"(
        collections = require('haylen.collections') lighting2d = require('haylen.lighting2d')
        icon = graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="8" fill="currentColor"/></svg>')
        buffer = collections.newFloatBuffer(8, 1) positions = collections.newFloatBuffer(6, 1)
        batch = graphics2d.newSpriteBatch(hero) batch:add({x = 1, y = 2}) batch:add({x = 3, y = 4}) baked = batch:bake()
        path = graphics2d.newPath() path:moveTo(0, 0) path:lineTo(40, 0) path:quadraticTo(50, 20, 40, 40) path:close()
        mesh = graphics2d.newMesh(hero, {{x = 0, y = 0}, {x = 10, y = 0}, {x = 0, y = 10}}, {1, 2, 3})
        camera = graphics2d.newCamera() rig = graphics2d.newCameraRig('follow', camera)
        parallax = graphics2d.newParallax(hero, {repeatX = true})
        slice = graphics2d.newNineSlice(hero, {borders = {2, 2, 2, 2}})
        tiles = graphics2d.newTileLayer(hero, {cellWidth = 4, cellHeight = 4}) tiles:defineFrame(1, {source = {0, 0, 4, 4}}) tiles:setCell(0, 0, 1)
        pixels = graphics2d.newPixelCanvas(32, 32)
        rich = text.newRichText('[b]Hi[/b] there', {size = 16})
        sprite = graphics2d.newSprite(hero, {x = 4, y = 4})
        spline = m.spline2d({{0, 0}, {40, 20}, {80, 0}})
        lamp = lighting2d.newLight({x = 20, y = 20, radius = 60})
        wall = lighting2d.newOccluder({points = {40, 0, 40, 40, 50, 40}})
        family = text.newFontFamily({regular = text.defaultFont()})
        target = graphics.newRenderTarget(16, 16)
        maskShape = function() graphics2d.drawCircle(8, 8, 8, '#FFFFFFFF') end
        laid = require('haylen.text').layout(nil, 'Laid out', {size = 16}) placement = m.transform2d({4, 4}, 0.3, {2, 2})
        card = {background = '#FFFFFFFF', radius = 10, shadows = {{y = 4, blur = 12, color = '#40000000'}}}
        tab = {background = '#FF4FA3E0', radius = {{16, 8}, {16, 8}, 0, 0}, border = {width = 2, color = '#FFFFFFFF', bottom = 0}}
        chip = {background = '#FF203040', radius = 12, cornerShape = 'continuous', outline = {width = 2, color = '#FF3080FF', offset = 2, style = 'dashed'}}
    )");
    const std::string frame = R"(
        rig:frame({{0, 0}, {10, 10}}, 4, 0.016)
        batch:writeFields(buffer, {'x', 'y'}, 1)
        batch:readFields(buffer, {'x', 'y'}, 1)
        mesh:setPositions({0, 0, 10, 0, 0, 10})
        mesh:setPositions(positions)
        graphics2d.beginTarget(target, camera, {clear = '#FF000000'})
        graphics2d.drawRect({0, 0, 4, 4}, '#FFFFFFFF')
        graphics2d.beginWorld(camera, {ambientLight = '#FF202020', postProcess = {blur = 1, bloomStrength = 0.5}})
        graphics2d.drawLight(lamp)
        graphics2d.drawLight({x = 10, y = 10, radius = 40})
        graphics2d.drawOccluder(wall)
        graphics2d.drawOccluder({points = {40, 0, 40, 40, 50, 40}})
        tiles:draw()
        parallax:draw(camera)
        camera:debugDraw()
        rig:debugDraw()
        graphics2d.beginScreen()
        graphics2d.draw(hero, 10, 10, {width = 20, height = 20, rotation = 0.5, color = '#FF0000FF', layer = 1, effect = {outlineWidth = 1, outlineColor = '#FF0000FF'}})
        graphics2d.drawVector(icon, 10, 10, {width = 32, height = 32})
        graphics2d.drawBatch(hero, {{x = 1, y = 2, width = 4, height = 4, data = {1, 2}}, {x = 5, y = 6}})
        graphics2d.drawBatch({hero, hero}, {{x = 1, y = 2, texture = 2}, {x = 5, y = 6, partColors = {red = '#FF0000FF'}}})
        graphics2d.drawBatch(hero, buffer, {fields = {'x', 'y'}, width = 4, height = 4})
        graphics2d.drawStatic(baked, 1, 2)
        graphics2d.drawRectOutline({0, 0, 10, 10}, 2, '#FFFFFFFF')
        graphics2d.drawLine(0, 0, 10, 10, 2, '#FFFFFFFF')
        graphics2d.drawCircle(10, 10, 5, '#FFFFFFFF')
        graphics2d.drawEllipse(10, 10, 5, 3, '#FFFFFFFF')
        graphics2d.drawRing(10, 10, 5, 2, '#FFFFFFFF')
        graphics2d.drawArc(10, 10, 5, 2, 0, 2, '#FFFFFFFF')
        graphics2d.drawPoints({1, 2, 3, 4}, {radius = 2, colors = {'#FF0000FF', '#00FF00FF'}})
        graphics2d.drawPoints(buffer, {radius = 2, color = '#FF0000FF'})
        graphics2d.drawShape({0, 0, 20, 20}, {radius = {1, 2, 3, 4}, borderWidth = 1})
        graphics2d.drawShape({0, 0, 20, 20}, {kind = 'ellipse', texture = hero, startAngle = 1, sweep = 2, softness = 4})
        graphics2d.drawBox({0, 0, 36, 26}, card)
        graphics2d.drawBox({40, 0, 36, 26}, tab)
        graphics2d.drawBox({80, 0, 36, 26}, chip)
        graphics2d.drawPolygon({{0, 0}, {10, 0}, {10, 10}}, '#FFFFFFFF')
        graphics2d.drawPolygon({{{0, 0}, {10, 0}, {10, 10}}, {{20, 0}, {30, 0}, {30, 10}}}, '#FFFFFFFF')
        graphics2d.drawPolyline({{0, 0}, {10, 10}, {20, 0}}, 2, '#FFFFFFFF')
        graphics2d.drawMesh(hero, {{x = 0, y = 0}, {x = 10, y = 0}, {x = 0, y = 10}}, {1, 2, 3}, {fadeEdges = false})
        graphics2d.drawStroke({0, 0, 10, 10, 20, 0}, {width = 2, widths = {1, 2, 3}, colors = {'#FF0000FF', '#00FF00FF', '#0000FFFF'}})
        graphics2d.drawStroke({0, 0, 10, 10, 20, 0}, {width = 2, dashes = {2, 1}})
        graphics2d.drawStroke(spline, {width = 2})
        graphics2d.drawStroke({0, 0, 10, 10, 20, 0, 30, 0}, {width = 2, count = 3, join = 'round', cap = 'round'})
        graphics2d.pushMask(maskShape) graphics2d.drawRect({0, 0, 16, 16}, '#FF00FF00') graphics2d.popMask()
        graphics2d.drawText(nil, 'Gold', 0, 0, {size = 16, gradient = {colors = {'#FFFF0000', '#FF0000FF'}}, outlineWidth = 1})
        graphics2d.drawText(family, 'Hello', 10, 10, {size = 16})
        text.measure(nil, 'Hello', {size = 16})
        graphics2d.drawNineSlice(slice, {0, 0, 50, 50}, '#FFFFFFFF', {borderScale = 2})
        graphics2d.drawMetaballs({1, 2, 3, 4}, 4, {color = '#FFFFFFFF'})
        graphics2d.drawImageBlend(hero, hero, {0, 0, 10, 10}, {pattern = 'dissolve', progress = 0.5})
        graphics2d.pushClip({0, 0, 10, 10}) graphics2d.pushFade({0, 0, 10, 10}, {length = 2, left = 1}) graphics2d.pushLayerOffset(2)
        graphics2d.popLayerOffset() graphics2d.popFade() graphics2d.popClip()
        graphics2d.pushTransform(placement) graphics2d.pushTint('#80FFFFFF') graphics2d.pushClip({0, 0, 40, 20}, 4)
        graphics2d.drawText(laid, 0, 0, {color = '#FFFFFFFF', layer = 1, colors = {{from = 0, to = 2, color = '#FFFF0000'}}})
        graphics2d.popClip() graphics2d.popTint() graphics2d.popTransform()
        path:fill(0, 0, {color = '#FFFFFFFF', rotation = 0.1})
        path:fill(0, 0, {fillRule = 'evenOdd', scaleX = 2, scaleY = 2})
        path:stroke(0, 0, {width = 4, dashes = {4, 2}})
        path:stroke(0, 0, {width = 2})
        mesh:draw(0, 0, {rotation = 1})
        batch:draw({layer = 1})
        sprite:draw()
        pixels:draw(0, 0, 32, 32)
        graphics2d.drawRichText(rich, 0, 0)
    )";
    const auto measure = [this](const std::string& body) {
        lua("require('haylen.scene').clear() require('haylen.scene').push({render = function() " + body + " end})");
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure("");
    EXPECT_EQ(measure(frame), empty);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 0U);
}

} // namespace haylen::lua::graphics2d
