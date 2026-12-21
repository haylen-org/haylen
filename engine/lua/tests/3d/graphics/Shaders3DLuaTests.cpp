#include <gtest/gtest.h>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// The shader packages of 3D that a Lua app reads once it uses 3D, which a script that requires `haylen.graphics3d` starts reading while it loads.
class Shaders3DLuaTest : public ::testing::Test {
  protected:
    [[nodiscard]] const haylen::graphics3d::Shaders3D& getShaders() {
        return fixture.engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
    }

    test::LuaFixture fixture;
};

TEST_F(Shaders3DLuaTest, StartsReadingThePackagesWhenAScriptRequiresTheModule) {
    fixture.runLua("require('haylen.math')");
    fixture.frames(3);
    EXPECT_FALSE(getShaders().isLoaded());

    fixture.runLua("require('haylen.graphics3d')");
    EXPECT_TRUE(fixture.frameUntil([this] { return getShaders().isLoaded(); }));
}

} // namespace haylen::lua::graphics3d
