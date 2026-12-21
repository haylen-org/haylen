#include <gtest/gtest.h>

#include "support/LuaFixture.hpp"

namespace haylen::lua::viewport {

TEST(ViewportLuaTest, ConvertsViewportCoordinates) {
    test::LuaFixture fixture;
    fixture.device().resize({960.0F, 540.0F});
    fixture.device().setSafeAreaInsets({.left = 20.0F, .top = 0.0F, .right = 0.0F, .bottom = 0.0F});
    fixture.frames(1);
    fixture.runLua("viewport = require('haylen.viewport')");

    EXPECT_EQ(fixture.lua("local w, h = viewport.designSize() return w .. 'x' .. h"), "1920.0x1080.0");
    EXPECT_EQ(fixture.lua("local x, y = viewport.pixelsPerUnit() return x .. 'x' .. y"), "0.5x0.5");
    EXPECT_EQ(fixture.lua("local x, y = viewport.toDesign(480, 270) return x .. ',' .. y"), "960.0,540.0");
    EXPECT_EQ(fixture.lua("local x, y = viewport.toFramebuffer(960, 540) return x .. ',' .. y"), "480.0,270.0");
    EXPECT_EQ(fixture.lua("return viewport.visibleRect().width"), "1920.0");
    EXPECT_EQ(fixture.lua("return viewport.safeRect().x"), "40.0");
    EXPECT_EQ(fixture.lua("return tostring(viewport.pixelRect())"), "Rect2D(0.0, 0.0, 960.0, 540.0)");
    EXPECT_EQ(fixture.lua("return viewport.scaling()"), "expand");
}

TEST(ViewportLuaTest, PlacesLetterboxedViewportsInPixels) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "design": {"scaling": "fit"}})"}});
    fixture.device().resize({1000.0F, 540.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.viewport').pixelRect())"), "Rect2D(20.0, 0.0, 960.0, 540.0)");
}

} // namespace haylen::lua::viewport
