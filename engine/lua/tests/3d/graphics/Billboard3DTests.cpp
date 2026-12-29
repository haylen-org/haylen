#include <gtest/gtest.h>

#include <string>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Adds sprites and texts to render worlds from Lua and draws them through a camera on the headless engine.
class Billboard3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics = require('haylen.graphics')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
            sheet = graphics.newTexture(64, 32)
            function f(...)
                local texts = {}
                for index, value in ipairs({...}) do
                    texts[index] = string.format('%.2f', value + 0)
                end
                return table.concat(texts, ' ')
            end
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Draws the world for one frame and returns the instances that reached the view, or the first error.
    std::string draw() {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(graphics3d.render, world, camera) if not ok then renderError = message end end})");
        fixture.frames(1);
        const std::string error = lua("return tostring(renderError)");
        return error == "nil" ? std::to_string(fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats().instances) : error;
    }

    test::LuaFixture fixture;
};

// A sprite takes a rectangle or the frame of an animation, keeps its options as properties and leaves the world with `remove`.
TEST_F(Billboard3DTest, ShowsSpritesWithTheirFrames) {
    fixture.runLua("sprite = world:addSprite({texture = sheet, frame = m.rect2d(32, 0, 32, 32), pivot = m.vec2(0.5, 1), pixelsPerMeter = 32, billboard = 'cylindrical', transform = m.compose({0, 1, 0})})");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return f(sprite.worldSize.x, sprite.worldSize.y, sprite.pivot.y, sprite.frame.source.x) .. ' ' .. sprite.billboard .. ' ' .. sprite.alphaMode .. ' ' .. tostring(sprite.valid)"), "1.00 1.00 1.00 32.00 cylindrical blend true");
    EXPECT_EQ(lua("return tostring(sprite.lit) .. ' ' .. tostring(sprite.depthTest) .. ' ' .. tostring(sprite.castsShadows) .. ' ' .. tostring(sprite.frame.pivot)"), "false true false nil");

    fixture.runLua("sprite.frame = {source = m.rect2d(0, 0, 16, 16), offset = m.vec2(4, 0), originalSize = m.vec2(32, 32), pivot = m.vec2(16, 32), duration = 0.1, events = {}}");
    fixture.runLua("sprite.color = {r = 1, g = 0, b = 0, a = 1} sprite.flipHorizontal = true sprite.size = m.vec2(64, 0) sprite.renderOrder = 3");
    EXPECT_EQ(lua("return f(sprite.worldSize.x, sprite.worldSize.y, sprite.frame.pivot.y, sprite.color.g) .. ' ' .. sprite.renderOrder .. ' ' .. tostring(sprite.flipHorizontal) .. ' ' .. tostring(sprite.texture == sheet)"), "2.00 1.00 32.00 0.00 3 true true");

    fixture.runLua("sprite.visible = false");
    EXPECT_EQ(draw(), "0");
    EXPECT_EQ(lua("sprite.visible = true local held = world:contains(sprite) world:remove(sprite) return tostring(held) .. ' ' .. tostring(world:contains(sprite)) .. ' ' .. tostring(sprite.valid)"), "true false false");
    EXPECT_EQ(draw(), "0");
}

TEST_F(Billboard3DTest, RefusesSpritesThatDrawNothing) {
    EXPECT_NE(lua("world:addSprite({})").find("A sprite of 3D needs a flat texture."), std::string::npos);
    EXPECT_NE(lua("world:addSprite({texture = sheet, frame = 3})").find("The \"frame\" of a sprite of 3D is a rectangle of its texture"), std::string::npos);
    EXPECT_NE(lua("world:addSprite({texture = sheet, frame = m.rect2d(60, 0, 16, 16)})").find("must lie inside its texture"), std::string::npos);
    EXPECT_NE(lua("world:addSprite({texture = sheet, billbord = 'spherical'})").find("Unknown option \"billbord\"."), std::string::npos);
    EXPECT_NE(lua("world:addSprite({texture = sheet, billboard = 'round'})").find("round"), std::string::npos);

    fixture.runLua("other = graphics3d.renderWorld(require('haylen.nodes').newWorld()) sprite = world:addSprite({texture = sheet})");
    EXPECT_NE(lua("other:remove(sprite)").find("This part belongs to another render world. Remove it from the world that you added it to."), std::string::npos);
    EXPECT_NE(lua("sprite.pixelsPerMeter = 0").find("must be a finite number above 0"), std::string::npos);
    EXPECT_EQ(lua("return f(sprite.pixelsPerMeter)"), "100.00");
}

// A text takes the style of 2D text without what its transform decides, changes through its properties and shows a rich text in place of its own.
TEST_F(Billboard3DTest, ShowsTexts) {
    fixture.runLua("text = world:addText({text = 'Harbor', style = {size = 50, outlineWidth = 2, colors = {{from = 1, to = 2, color = {r = 1, g = 0, b = 0, a = 1}}}}, billboard = 'spherical', screenSize = true})");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return text.text .. ' ' .. text.billboard .. ' ' .. tostring(text.screenSize) .. ' ' .. tostring(text.font) .. ' ' .. tostring(text.richText) .. ' ' .. f(text.anchor.x) .. ' ' .. tostring(text.worldSize.x > 50)"), "Harbor spherical true nil nil 0.50 true");

    fixture.runLua("wide = text.worldSize.x text:setStyle({size = 25}) text.text = 'Pier'");
    EXPECT_EQ(lua("return tostring(text.worldSize.x < wide / 2) .. ' ' .. text.text"), "true Pier");
    fixture.runLua("rich = require('haylen.text').newRichText('[b]Dock[/b]', {size = 20}) text.richText = rich text.font = require('haylen.text').fontFamily('monospace')");
    EXPECT_EQ(lua("return tostring(text.richText == rich) .. ' ' .. tostring(text.font == require('haylen.text').fontFamily('monospace'))"), "true true");
    EXPECT_EQ(draw(), "1");

    EXPECT_NE(lua("text:setStyle({rotation = 1})").find("takes no anchor, rotation, scale or pixel snap"), std::string::npos);
    EXPECT_NE(lua("world:addText({text = 'A', style = {colour = 1}})").find("Unknown option \"colour\"."), std::string::npos);
    fixture.runLua("world:remove(text)");
    EXPECT_EQ(lua("return tostring(text.valid) .. ' ' .. tostring(world:contains(text))"), "false false");
}

// A text path measures the curve it follows, and a text on it keeps a copy.
TEST_F(Billboard3DTest, BendsTextsAlongCurves) {
    fixture.runLua("path = graphics3d.newTextPath(m.spline3d({m.vec3(0, 0, 0), m.vec3(2, 0, 0), m.vec3(4, 0, 0)}), {alignment = 'center', distance = 0.1})");
    EXPECT_EQ(lua("return f(path.length, path.distance, path:textStart(1), path:frame(2).position.x, path:frame(2).normal.y) .. ' ' .. path.alignment .. ' ' .. tostring(path.closed)"), "4.00 0.10 1.50 2.00 1.00 center false");

    fixture.runLua("sign = world:addText({text = 'Along', path = path}) path.offset = 1");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return f(sign.path.offset)"), "0.00");
    EXPECT_NE(lua("sign.billboard = 'spherical'").find("A text along a path stays on its curve"), std::string::npos);
    EXPECT_EQ(lua("sign.path = nil sign.billboard = 'spherical' return tostring(sign.path)"), "nil");
    EXPECT_NE(lua("graphics3d.newTextPath({})").find("A text path of 3D follows a curve of \"haylen.math\""), std::string::npos);
    EXPECT_NE(lua("path.offset = 1 / 0").find("must be a finite number of meters"), std::string::npos);
}

// A pickable sprite answers the rays of its world with itself as the part of the hit, at its size on the screen through a camera, and a name over it lets them pass.
TEST_F(Billboard3DTest, MeetsTheRaysOfItsWorldWhilePickable) {
    // clang-format off
    fixture.runLua(R"(
        sprite = world:addSprite({texture = sheet, pixelsPerMeter = 32, pickable = true})
        ray = m.ray3d(m.vec3(0, 0, 4), m.vec3(0, 0, -1))
        camera = graphics3d.newCamera({position = m.vec3(0, 0, 10)})
    )");
    // clang-format on
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("local hit = world:raycast(ray) return f(hit.distance, hit.uv.x, hit.uv.y) .. ' ' .. tostring(hit.part == sprite) .. ' ' .. tostring(sprite.pickable)"), "4.00 0.50 0.50 true true");
    fixture.runLua("sprite.screenSize = true");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return tostring(world:raycast(ray)) .. ' ' .. tostring(world:raycast(ray, {camera = camera}).part == sprite)"), "nil true");
    fixture.runLua("sprite.pickable = false");
    EXPECT_EQ(draw(), "1");
    EXPECT_EQ(lua("return tostring(world:raycast(ray, {camera = camera}))"), "nil");
}

// The `sprite3d` and `text3d` components of 3D nodes show at their nodes, with a texture and a font that code gives them.
TEST_F(Billboard3DTest, ShowsThemAtNodes) {
    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        marker = tree:add({position = m.vec3(0, 0, 0)}):addComponent('sprite3d', {billboard = 'spherical', pixelsPerMeter = 64})
        name = tree:add({position = m.vec3(0, 1, 0)}):addComponent('text3d', {text = 'Ada', size = 20})
        graphics3d.setTexture(marker, sheet)
        graphics3d.setFont(name, require('haylen.text').fontFamily('monospace'))
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(draw(), "2");
    EXPECT_NE(lua("graphics3d.setTexture(name, sheet)").find("needs a component of the type \"sprite3d\""), std::string::npos);
    EXPECT_NE(lua("graphics3d.setFont(marker, require('haylen.text').fontFamily('monospace'))").find("needs a component of the type \"text3d\""), std::string::npos);
}

// The rays, the picks and the rectangles of a tree find the nodes by the meshes and the sprites that they show, pass what the app added to the render world itself, and stay out of what the interface covers.
TEST_F(Billboard3DTest, FindsNodesByWhatTheyShow) {
    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(nodesWorld)
        mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, pickable = true})
        material = graphics3d.newMaterial()
        ship = tree:add({name = 'ship', position = m.vec3(-1, 0, 0)})
        graphics3d.setMesh(ship:addComponent('mesh3d'), mesh, {material})
        marker = tree:add({name = 'marker', position = m.vec3(1.5, 0, 0)})
        graphics3d.setTexture(marker:addComponent('sprite3d', {pixelsPerMeter = 64, pickable = true}), sheet)
        world:add({mesh = mesh, materials = {material}, transform = m.compose({-1, 0, 1})})
        view = m.rect2d(0, 0, 100, 100)
        function names(nodes)
            local found = {}
            for index, node in ipairs(nodes) do found[index] = node.name end
            table.sort(found)
            return table.concat(found, ' ')
        end
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(draw(), "3");

    EXPECT_EQ(lua("local hit = tree:raycast(m.ray3d(m.vec3(-1, 0, 5), m.vec3(0, 0, -1))) return hit.node.name .. ' ' .. f(hit.distance, hit.point.x, hit.normal.z) .. ' ' .. hit.triangle"), "ship 5.00 -1.00 1.00 1");
    EXPECT_EQ(lua("local hit = tree:pick(camera, 76, 50, {destination = view}) return tostring(hit.node == marker) .. ' ' .. f(hit.uv.x, hit.uv.y)"), "true 0.50 0.50");
    EXPECT_EQ(lua("return tostring(tree:pick(camera, 50, 5, {destination = view}))"), "nil");
    EXPECT_EQ(lua("return names(tree:pickRect(camera, m.rect2d(100, 100, -100, -100), {destination = view}))"), "marker ship");
    EXPECT_EQ(lua("local rect = m.rect2d(30, 45, 65, 15) return names(tree:pickRect(camera, rect, {destination = view})) .. ', ' .. names(tree:pickRect(camera, rect, {destination = view, whole = true}))"), "marker ship, marker");

    // A label that lies inside the rectangle does not select the ship as a whole, whose mesh the rectangle cuts.
    fixture.runLua("graphics3d.setTexture(ship:addComponent('sprite3d', {pixelsPerMeter = 512, pickable = true}), sheet)");
    fixture.frames(1);
    EXPECT_EQ(lua("local rect = m.rect2d(30, 45, 65, 15) return names(tree:pickRect(camera, rect, {destination = view, whole = true})) .. ', ' .. #world:queryFrustum(camera:frustum(rect, view), {camera = camera, whole = true})"), "marker, 2");

    fixture.runLua("ui = require('haylen.ui') ui.mount(ui.column{ui.panel{width = 600, height = 600}}, {placement = 'screen'})");
    fixture.frames(2);
    EXPECT_EQ(lua("return tostring(tree:pick(camera, 76, 50, {destination = view})) .. ' ' .. tree:pick(camera, 76, 50, {destination = view, throughUi = true}).node.name"), "nil marker");
}

} // namespace haylen::lua::graphics3d
