#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "debug/StatsWindow.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::debug {

// The switch of a drawing turns it on as the API does, and follows the drawing when the API turns it off, also for a drawing named like a section of the window.
TEST(StatsWindowTest, TurnsTheDrawingsFromTheirSwitches) {
    test::UiFixture fixture;
    DebugPlugin& plugin = fixture.getEngine().getService<DebugPlugin>();
    const core::Connection drawer = plugin.addDrawer("Scenes", [](const DebugDrawClient&) {});
    plugin.setStatsMode(StatsDisplay::Mode::Full);
    fixture.frames(2);

    const std::shared_ptr<ui::Gui> gui = plugin.findWindow(StatsWindow::kTitle);
    ASSERT_NE(gui, nullptr);
    gui->set("sections", {{"expanded", core::Json::array({"drawings"})}});
    fixture.frames(2);

    std::vector<std::string> names;
    plugin.readDrawingNames(names);
    const auto found = std::ranges::find(names, "Scenes");
    ASSERT_NE(found, names.end());
    const std::string id = std::string(StatsWindow::kDrawingPrefix) + std::to_string(found - names.begin());
    fixture.click(*gui, id);
    EXPECT_TRUE(plugin.isDrawing("Scenes"));

    plugin.setDrawing("Scenes", false);
    fixture.frames(2);
    const std::optional<core::Json> toggle = gui->getProperties(id);
    ASSERT_TRUE(toggle.has_value());
    EXPECT_EQ(toggle->at("checked"), false);
}

} // namespace haylen::debug
