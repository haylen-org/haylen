#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaComponentFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::lua::graphics3d {

// Shows the glTF test files in the model views of `haylen.ui` from Lua on the headless engine.
class ModelView3DTest : public ::testing::Test, public test::LuaComponentFixture {
  protected:
    ModelView3DTest() : LuaComponentFixture(test::GltfFiles::getPackageFiles()) {}
};

// A model view takes its model, animation, background and text from Lua, refuses a background that lets what lies behind it show through, and a model that does not load stops the app with the name of its file.
TEST_F(ModelView3DTest, ShowsAModelFromLua) {
    ASSERT_TRUE(getLuaFixture().readShaders3D());
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.modelView3d{id = 'view', model = 'character.glb', animation = 'Wave', accessibilityLabel = 'Character', width = 240, height = 180}}, {placement = 'screen'})");
    ASSERT_TRUE(getLuaFixture().frameUntil([this] { return !test::UiFixture::inspect(getUi()).images.empty(); }));
    EXPECT_EQ(getLuaFixture().lua("local view = gui:get('view') return table.concat({view.model, view.animation, view.background, view.accessibilityLabel}, ' ')"), "character.glb Wave #FF2A2F38 Character");
    EXPECT_NE(getLuaFixture().lua("gui:set('view', {background = '#80000000'})").find("\"background\""), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);

    getLuaFixture().runLua("gui:set('view', {model = 'missing.glb'})");
    ASSERT_TRUE(getLuaFixture().frameUntil([this] { return getEngine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The model view could not show the model \"missing.glb\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
