#include <gtest/gtest.h>

#include <string>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/LuaComponentFixture.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

class ModelTest : public ::testing::Test, public test::LuaComponentFixture {
  protected:
    // Clicks the center of a node of the GUI that the global `form` holds, whose bounds Lua reports in design coordinates.
    void clickNode(const std::string& id) {
        const float x = std::stof(getLuaFixture().lua("local b = form:bounds('" + id + "') return b.x + b.width / 2"));
        const float y = std::stof(getLuaFixture().lua("local b = form:bounds('" + id + "') return b.y + b.height / 2"));
        click(haylen::math::Vec2{x, y} - getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin());
    }
};

// Bound nodes show the fields of the model, write back what the person changes and follow the fields that the app changes, until the GUI lets the model go.
TEST_F(ModelTest, BindsTheNodesOfAGuiToTheFieldsOfAModelBothWays) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        settings = ui.newModel({music = true, volume = 0.25, name = 'Ada'})
        changes = {}
        settings:on('change', function(change) changes[#changes + 1] = change.field .. '=' .. tostring(change.value) end)
        form = ui.mount(ui.column{
            ui.checkbox{id = 'music', text = 'Music', bind = {checked = 'music'}},
            ui.slider{id = 'volume', bind = {value = 'volume'}},
            ui.label{id = 'name', bind = {text = 'name'}},
        }, {placement = 'screen', model = settings})
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return tostring(form:get('music').checked) .. ' ' .. form:get('volume').value .. ' ' .. form:get('name').text"), "true 0.25 Ada");
    EXPECT_EQ(getLuaFixture().lua("return tostring(form.model == settings) .. ' ' .. form:get('name').bind.text .. ' ' .. tostring(settings.fields.missing)"), "true name nil");

    clickNode("music");
    EXPECT_EQ(getLuaFixture().lua("return tostring(settings.fields.music) .. ' ' .. table.concat(changes, ', ')"), "false music=false");

    getLuaFixture().runLua("settings.fields.name = 'Grace' settings.fields.volume = 0.75 settings.fields.name = 'Grace'");
    frames(1);
    EXPECT_EQ(getLuaFixture().lua("return form:get('name').text .. ' ' .. form:get('volume').value .. ' ' .. table.concat(changes, ', ')"), "Grace 0.75 music=false, name=Grace, volume=0.75");

    // A field that goes away leaves its nodes as they show, and they follow it again once it holds a value.
    getLuaFixture().runLua("changes = {} settings.fields.name = nil settings.fields.never = nil");
    frames(1);
    EXPECT_EQ(getLuaFixture().lua("return form:get('name').text .. ' ' .. tostring(settings.fields.name) .. ' ' .. table.concat(changes, ', ')"), "Grace nil name=nil");
    getLuaFixture().runLua("settings.fields.name = 'Joan' settings.fields.name = nil settings.fields.name = 'Grace'");
    frames(1);
    EXPECT_EQ(getLuaFixture().lua("return form:get('name').text"), "Grace");

    getLuaFixture().runLua("form.model = nil settings.fields.name = 'Lin'");
    frames(1);
    EXPECT_EQ(getLuaFixture().lua("return form:get('name').text .. ' ' .. tostring(form.model)"), "Grace nil");
}

TEST_F(ModelTest, RefusesWrongFieldsBindingsAndValues) {
    getLuaFixture().runLua("ui = require('haylen.ui') settings = ui.newModel({volume = 0.5})");
    EXPECT_EQ(getLuaFixture().lua("return ui.newModel({on = 1, fields = 'kept'}).fields.fields"), "kept") << "The fields of a model share no name with its methods.";
    EXPECT_NE(getLuaFixture().lua("return select(2, pcall(function() settings.volume = 1 end))").find("volume"), std::string::npos);
    EXPECT_EQ(getLuaFixture().lua("return select(2, pcall(ui.newModel, {1, 2}))"), "A model of the UI takes a table of fields, such as \"{volume = 0.7, name = 'Ada'}\".");
    EXPECT_NE(getLuaFixture().lua("return select(2, pcall(function() settings.fields.picture = print end))").find("The field \"picture\" of a model of the UI takes a boolean, a number, a string or a table of them, not a function."), std::string::npos);
    EXPECT_EQ(getLuaFixture().lua("return select(2, pcall(settings.on, settings, 'tap', print))"), "A model of the UI has no event \"tap\". Its only event is \"change\".");
    EXPECT_NE(getLuaFixture().lua("ui.mount(ui.label{bind = {nothing = 'volume'}})").find("must map properties of the node to fields of the model of its GUI"), std::string::npos);
    EXPECT_EQ(getLuaFixture().lua("return select(2, pcall(ui.mount, ui.label{}, {model = 3}))"), "The model of a GUI is a model that \"ui.newModel\" makes, or nil to let the GUI go of its model.");

    getLuaFixture().runLua("refused = ui.mount(ui.slider{bind = {value = 'volume'}}, {placement = 'screen', model = ui.newModel({volume = 'loud'})})");
    frames(1);
    const haylen::core::AppError* error = getEngine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(std::string(error->what()).find("The field \"volume\" of the model holds a value that the node that binds it refuses."), std::string::npos);
    EXPECT_TRUE(getEngine().clearError());
}

} // namespace haylen::lua::ui
