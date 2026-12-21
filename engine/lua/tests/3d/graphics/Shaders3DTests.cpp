#include <gtest/gtest.h>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// The shader packages of 3D that a Lua app reads once it uses 3D, which a script that requires `haylen.graphics3d` starts reading while it loads.
class Shaders3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] const haylen::graphics3d::Shaders3D& getShaders() {
        return fixture.engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
    }

    test::LuaFixture fixture;
};

TEST_F(Shaders3DTest, StartsReadingThePackagesWhenAScriptRequiresTheModule) {
    fixture.runLua("require('haylen.math')");
    fixture.frames(3);
    EXPECT_FALSE(getShaders().isLoaded());

    fixture.runLua("require('haylen.graphics3d')");
    EXPECT_TRUE(fixture.frameUntil([this] { return getShaders().isLoaded(); }));
}

// The features of 3D that an app keeps read in the order of their names, and an app without the key keeps every feature.
TEST_F(Shaders3DTest, ListsTheFeaturesThatTheAppKeeps) {
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.graphics3d').features())"), "nil");

    test::LuaFixture kept({{"haylen.json", R"({"name": "Features", "identifier": "com.haylen.app.features", "graphics3d": {"features": ["skinning", "shadows"]}})"}});
    EXPECT_EQ(kept.lua("return table.concat(require('haylen.graphics3d').features(), ',')"), "shadows,skinning");
}

} // namespace haylen::lua::graphics3d
