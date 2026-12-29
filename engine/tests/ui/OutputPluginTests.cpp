#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "BoardPlugin.h"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "platform/OutputReport.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A plugin of C runs a scoreboard on the second screen of the device, through the contract alone.
class OutputPluginTest : public ::testing::Test, public test::UiFixture {
  protected:
    OutputPluginTest() : test::UiFixture(std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.appPlugins = {{.id = "c-board", .entry = &haylen_plugin_c_board}}})) {}

    // The element with the label in the last tree that the window of the output received.
    [[nodiscard]] std::optional<platform::AccessibilityElement> find(std::uint32_t output, std::string_view label) {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        const auto last = std::ranges::find(trees.rbegin(), trees.rend(), output, [](const auto& tree) { return tree.output; });
        if (last == trees.rend()) {
            return std::nullopt;
        }

        const auto found = std::ranges::find(last->elements, label, &platform::AccessibilityElement::label);
        return found == last->elements.end() ? std::nullopt : std::optional(*found);
    }
};

TEST_F(OutputPluginTest, ShowsItsGuiOnTheScreenThatConnectsAndHearsItsPresses) {
    frames(1);
    getFixture().device().setAccessibilityTreeWanted(true);
    getFixture().device().setDisplays({
        {.id = "headless", .name = "headless", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1040.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .primary = true},
        {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1600.0F, 900.0F}, .workArea = {1920.0F, 0.0F, 1600.0F, 900.0F}, .pixelDensity = 2.0F, .refreshRate = 60.0F},
    });
    getEngine().handleEvent({.type = platform::Event::Type::DisplaysChanged});
    ASSERT_EQ(getEngine().getOutputs().getAll().size(), 1U);
    const std::uint32_t output = getEngine().getOutputs().getAll().front()->getId();
    getFixture().device().setOutputReport(output, {.surface = gpu::Surface{.size = {.width = 1600, .height = 900, .windowWidth = 1600, .windowHeight = 900}}, .pixelDensity = 2.0F});
    getEngine().handleEvent({.type = platform::Event::Type::OutputChanged, .output = output});
    frames(3);
    EXPECT_TRUE(find(output, "0").has_value());

    // The tree of the output is in the pixels of its target, two for each point.
    const std::optional<platform::AccessibilityElement> add = find(output, "Add a point");
    ASSERT_TRUE(add.has_value());
    const math::Vec2 place = add->box.getCenter() * 0.5F;
    for (const platform::Event::Type type : {platform::Event::Type::MouseDown, platform::Event::Type::MouseUp}) {
        getEngine().handleEvent({.type = type, .position = place, .output = output});
        frames(2);
    }

    frames(2);
    EXPECT_TRUE(find(output, "1").has_value());
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::ui
