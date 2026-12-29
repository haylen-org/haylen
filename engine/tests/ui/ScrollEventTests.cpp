#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ScrollEventTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Mounts a GUI whose node with the id `area` hears how its content scrolls.
    std::shared_ptr<Gui> mountListening(const std::string& json) {
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        for (const Component::Notice notice : {Component::Notice::ScrollStart, Component::Notice::OffsetChange, Component::Notice::ScrollEnd}) {
            gui->listen("area", notice, true);
        }

        getUi().mount(gui, 0);
        frames(3);
        clearEvents();
        return gui;
    }

    // Swipes over the area and checks that it starts, moves and rests in this order.
    void expectAWholeScroll(const Gui& gui) {
        const math::Vec2 center = getBounds(gui, "area").getCenter();
        swipe(center + math::Vec2{0.0F, 60.0F}, center - math::Vec2{0.0F, 60.0F});
        const std::vector<std::string> names = getEventNames();
        const auto start = std::ranges::find(names, "area:scrollStart");
        const auto moved = std::ranges::find(names, "area:offsetChange");
        const auto end = std::ranges::find(names, "area:scrollEnd");
        ASSERT_NE(start, names.end());
        ASSERT_NE(moved, names.end());
        ASSERT_NE(end, names.end());
        EXPECT_LE(start - names.begin(), moved - names.begin());
        EXPECT_LT(moved - names.begin(), end - names.begin());
        EXPECT_EQ(countEvents("area:scrollStart"), 1U);
        EXPECT_EQ(countEvents("area:scrollEnd"), 1U);
        EXPECT_GT(findLastEvent("offsetChange").value.at("maxOffset").get<float>(), 0.0F);
        EXPECT_EQ(findLastEvent("scrollEnd").value.at("offset"), findLastEvent("offsetChange").value.at("offset"));
    }
};

// A finger that scrolls an area tells its start, every offset and its rest, and an area at rest tells nothing.
TEST_F(ScrollEventTest, TellsTheWayOfAFinger) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "height": 200, "children": [{"kind": "column", "children": [)" + labels(60) + "]}]}]}");
    frames(10);
    EXPECT_TRUE(getEventNames().empty());
    expectAWholeScroll(*gui);
}

// A script that scrolls at once changes the offset without a scroll that starts and ends.
TEST_F(ScrollEventTest, TellsAJumpAsAChangeOfTheOffset) {
    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "height": 200, "children": [{"kind": "column", "children": [)" + labels(60) + "]}]}]}");
    gui->command(getUi().getContext(), "area", "scrollTo", {{"offset", 120}, {"animated", false}});
    frames(3);
    EXPECT_EQ(countEvents("area:offsetChange"), 1U);
    EXPECT_EQ(countEvents("area:scrollStart") + countEvents("area:scrollEnd"), 0U);
    EXPECT_NEAR(findLastEvent("offsetChange").value.at("offset").get<float>(), 120.0F, 1.0F);
}

TEST_F(ScrollEventTest, TellsTheWayOfACollection) {
    std::vector<CollectionItems::Item> items(60);
    for (std::size_t index = 0; index < items.size(); ++index) {
        items[index] = {.id = "i" + std::to_string(index), .type = "row", .fields = {{"title", "Item"}}};
    }

    auto gui = mountListening(R"({"kind": "column", "children": [{"kind": "collection", "id": "area", "height": 200, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}}]})");
    const auto source = std::make_shared<CollectionItems>();
    source->assign(std::move(items));
    dynamic_cast<Collection&>(getComponent(*gui, "area")).setSource(source);
    frames(5);
    clearEvents();
    expectAWholeScroll(*gui);
}

} // namespace haylen::ui
