#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingNativeViews.hpp"

namespace haylen::lua::ui {

class NativeViewTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    NativeViewTest() : NativeViewTest(std::make_shared<test::RecordingNativeViews>()) {}

    [[nodiscard]] test::RecordingNativeViews& getViews() const noexcept {
        return *views;
    }

  private:
    explicit NativeViewTest(std::shared_ptr<test::RecordingNativeViews> made) : test::LuaUiFixture({}, makeOptions(made)), views(std::move(made)) {
        views->addView("map");
    }

    [[nodiscard]] static test::EngineFixture::Options makeOptions(std::shared_ptr<test::RecordingNativeViews> made) {
        test::EngineFixture::Options options;
        options.nativeViews = std::move(made);
        return options;
    }

    std::shared_ptr<test::RecordingNativeViews> views;
};

TEST_F(NativeViewTest, CallsThePluginOfTheViewAndHearsItsEvents) {
    test::LuaFixture& script = getFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        async = require('async')
        heard = {}
        page = ui.mount(ui.column{ui.nativeView{id = 'map', plugin = 'maps', view = 'map', params = {zoom = 3}, width = 200, height = 100,
            onReady = function() heard[#heard + 1] = 'ready' end,
            onNativeEvent = function(event) heard[#heard + 1] = event.kind .. ' ' .. event.data end}}, {placement = 'screen'})
        map = page:node('map')
    )");
    // clang-format on
    EXPECT_NE(script.lua("map:callAsync('setZoom', {zoom = 12})").find("The \"nativeView\" node shows no view yet"), std::string::npos);
    ASSERT_TRUE(script.frameUntil([&] { return script.lua("return #heard") == "1"; }));

    script.runLua("async.spawn(function() heard[#heard + 1] = 'zoom ' .. map:callAsync('setZoom', {zoom = 12}):await().zoom end)");
    ASSERT_TRUE(script.frameUntil([&] { return script.device().getPlatformCalls().size() == 1; }));
    const auto& call = script.device().getPlatformCalls()[0];
    EXPECT_EQ(call.method, "maps.setZoom");
    EXPECT_EQ(haylen::core::Json::parse(call.paramsJson), haylen::core::Json({{"zoom", 12}, {"view", getViews().getLast().getId()}}));
    EXPECT_EQ(haylen::core::Json::parse(getViews().getLast().getParams()), haylen::core::Json({{"zoom", 3}}));

    getEngine().getPlatform().resolve(call.id, true, R"({"zoom": 12})");
    ASSERT_TRUE(script.frameUntil([&] { return script.lua("return #heard") == "2"; }));
    getViews().getLast().report({.kind = haylen::platform::NativeViewsClient::EventKind::Plugin, .name = "moved", .data = R"({"x":1})"});
    ASSERT_TRUE(script.frameUntil([&] { return script.lua("return #heard") == "3"; }));
    EXPECT_EQ(script.lua("return table.concat(heard, ', ')"), R"(ready, zoom 12, moved {"x":1})");

    EXPECT_NE(script.lua("map:callAsync('setZoom', {view = 2})").find("hold no \"view\""), std::string::npos);
    script.runLua("label = ui.mount(ui.label{id = 'title', text = 'Map'}, {placement = 'screen'})");
    EXPECT_NE(script.lua("label:node('title'):callAsync('setZoom')").find("Only a \"nativeView\" node has \"callAsync\"."), std::string::npos);
}

// The element of a view that the platform shows itself names the view by the number that its calls carry.
TEST_F(NativeViewTest, NamesItsViewInTheElementsOfScreenReaders) {
    test::LuaFixture& script = getFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        accessibility = require('haylen.accessibility')
        accessibility.setTreeEnabled(true)
        ui.mount(ui.column{ui.nativeView{plugin = 'maps', view = 'map', width = 200, height = 100}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(2);
    // clang-format off
    EXPECT_EQ(script.lua(R"(
        for _, element in ipairs(accessibility.elements()) do
            if element.nativeView ~= nil then return element.role .. ' ' .. element.nativeView end
        end
    )"), "group " + std::to_string(getViews().getLast().getId()));
    // clang-format on
}

} // namespace haylen::lua::ui
