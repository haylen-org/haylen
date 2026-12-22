#include <gtest/gtest.h>

#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/debug/ConsoleClient.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "support/UiFixture.hpp"

namespace haylen::debug {

// The developer console inspects the GUIs of the app, so the terminal of a running app reaches the tree, the style, the focus, the events and the counters on every platform.
class GuiCommandsTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Runs a line of the console and returns its output, which fails the test when the line fails.
    std::string run(std::string_view line) {
        const ConsoleClient::Result result = getEngine().getClient<ConsoleClient>().run(line);
        EXPECT_TRUE(result.ok) << result.output;
        return std::string(result.output);
    }
};

TEST_F(GuiCommandsTest, ListsTheTreeTheStyleTheFocusAndTheCountersOfTheGuis) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}, {"kind": "label", "id": "title", "text": "Harbor"}]})");
    frames(3);

    const std::string tree = run("guiTree");
    EXPECT_NE(tree.find("button \"play\""), std::string::npos) << tree;
    EXPECT_NE(tree.find("label \"title\""), std::string::npos) << tree;

    const std::string style = run("guiStyle play");
    EXPECT_NE(style.find("The node \"play\" resolves its style"), std::string::npos) << style;
    EXPECT_FALSE(getEngine().getClient<ConsoleClient>().run("guiStyle missing").ok);

    const std::string focus = run("guiFocus");
    EXPECT_NE(focus.find("button \"play\""), std::string::npos) << focus;
    EXPECT_NE(focus.find("The search of the focus saw"), std::string::npos) << focus;

    const ui::LayoutStats& layout = getUi().getContext().getLastLayoutStats();
    const std::string counters = run("guiCounters");
    EXPECT_NE(counters.find(std::format("Layout: {} measures, {} from the cache, {} arranges.", layout.measures, layout.cacheHits, layout.arranges)), std::string::npos) << counters;
    EXPECT_NE(counters.find("Style: "), std::string::npos) << counters;
    EXPECT_NE(counters.find("Paint: "), std::string::npos) << counters;
}

TEST_F(GuiCommandsTest, LogsTheEventsAndDrawsTheLayoutBoundsOnRequest) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    const ui::GuiInspector& inspector = getUi().getContext().getInspector();

    run("guiEvents true");
    EXPECT_TRUE(inspector.isInspecting());
    click(*gui, "play");
    EXPECT_NE(run("guiEvents").find("reported \"click\""), std::string::npos);
    run("guiEvents false");
    EXPECT_FALSE(inspector.isInspecting());

    run("layoutBounds");
    EXPECT_TRUE(inspector.isLayoutBoundsVisible());
    run("layoutBounds false");
    EXPECT_FALSE(inspector.isLayoutBoundsVisible());
}

} // namespace haylen::debug
