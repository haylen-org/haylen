#include <gtest/gtest.h>

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Runtime.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

// A plugin of any language takes the texture of a script through `haylen.graphics.Textures` and hands it back as the texture that scripts know.
class ContractTexturesTest : public ::testing::Test {
  protected:
    // A method of a plugin that keeps the texture of a script by a handle of its own.
    static int keep(lua_State* L) {
        const auto textures = Runtime::getEngine(L).getClient<haylen::graphics::TexturesClient>();
        lua_pushinteger(L, static_cast<lua_Integer>(textures.fromInstance(ContractValues::readInstance(L, 1), 0)));
        return 1;
    }

    // A method of a plugin that hands out the texture of its handle.
    static int give(lua_State* L) {
        const auto textures = Runtime::getEngine(L).getClient<haylen::graphics::TexturesClient>();
        ContractValues::pushInstance(L, textures.getInstance(static_cast<HaylenHandle>(luaL_checkinteger(L, 1))));
        return 1;
    }
};

TEST_F(ContractTexturesTest, ATextureOfAScriptComesBackFromThePluginThatKeptIt) {
    test::LuaFixture fixture;
    lua_register(fixture.lua(), "keep", &Binding::native<&keep>);
    lua_register(fixture.lua(), "give", &Binding::native<&give>);
    fixture.runLua("graphics = require('haylen.graphics') handle = keep(graphics.newTexture(6, 4)) collectgarbage() texture = give(handle)");
    EXPECT_EQ(fixture.lua("return texture.width .. ' ' .. texture.height"), "6 4");
    EXPECT_NE(fixture.lua("return keep(graphics.newRenderTarget(4, 4))").find("The object is no texture of the engine."), std::string::npos);
}

} // namespace haylen::lua::graphics
