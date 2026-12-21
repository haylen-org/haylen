#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiHandover.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class GuiHandoverTest : public ::testing::Test, public test::UiFixture {
  protected:
    // clang-format off
    static constexpr const char* kTree = R"({"kind": "column", "gap": 0, "children": [
        {"kind": "button", "id": "first", "text": "First"},
        {"kind": "button", "id": "second", "text": "Second"},
        {"kind": "scroll", "id": "page", "height": 200, "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "label", "id": "top", "text": "Top", "height": 300},
            {"kind": "label", "id": "bottom", "text": "Bottom", "height": 300}
        ]}]},
        {"kind": "collection", "id": "list", "height": 300, "gap": 0, "selection": "multiple", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}}
    ]})";
    // clang-format on

    // Mounts the tree with forty items in its list.
    std::shared_ptr<Gui> mountTree() {
        std::shared_ptr<Gui> gui = mount(kTree);
        std::vector<CollectionItems::Item> items(40);
        for (std::size_t index = 0; index < items.size(); ++index) {
            const std::string id = "i" + std::to_string(index + 1);
            items[index] = {.id = id, .fields = {{"title", id}}};
        }

        auto source = std::make_shared<CollectionItems>();
        source->assign(std::move(items));
        gui->getCollection("list").setSource(source);
        frames(3);
        return gui;
    }

    // Builds the GUI again as a hot reload does: the handover keeps the GUI, the GUI leaves, and the new one mounts before the next frame.
    std::shared_ptr<Gui> rebuild(const Gui& gui) {
        getUi().getContext().getHandover().keep(gui);
        getUi().unmount(gui);
        return mountTree();
    }
};

TEST_F(GuiHandoverTest, KeepsTheFocusTheScrollsAndTheSelectionOfAGuiBuiltAgain) {
    auto gui = mountTree();
    const float unscrolled = getBounds(*gui, "top").y;
    gui->command(getUi().getContext(), "second", "focus", core::Json::object());
    wheel(getBounds(*gui, "page").getCenter(), -2.0F);
    gui->getCollection("list").setScrollOffset(240.0);
    gui->set("list", {{"selected", core::Json::array({"i3", "i7"})}});
    frames(20);
    ASSERT_TRUE(isFocused(*gui, "second"));
    const float scrolled = getBounds(*gui, "top").y;
    ASSERT_NE(scrolled, unscrolled);

    auto rebuilt = rebuild(*gui);
    frames(3);
    EXPECT_TRUE(isFocused(*rebuilt, "second"));
    EXPECT_FLOAT_EQ(getBounds(*rebuilt, "top").y, scrolled);
    EXPECT_NEAR(rebuilt->getCollection("list").getScrollOffset(), 240.0, 0.5);
    EXPECT_EQ(rebuilt->getCollection("list").getProperties().at("selected"), core::Json::array({"i3", "i7"}));
}

// The handover forgets the GUIs it kept as the next frame begins, and a GUI whose root has another key takes nothing.
TEST_F(GuiHandoverTest, GivesOnlyToAGuiOfTheSameRootBeforeTheNextFrame) {
    auto gui = mountTree();
    gui->command(getUi().getContext(), "second", "focus", core::Json::object());
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "second"));

    getUi().getContext().getHandover().keep(*gui);
    frames(1);
    getUi().unmount(*gui);
    auto late = mountTree();
    frames(2);
    EXPECT_FALSE(isFocused(*late, "second"));

    late->command(getUi().getContext(), "second", "focus", core::Json::object());
    frames(2);
    getUi().getContext().getHandover().keep(*late);
    getUi().unmount(*late);
    auto other = mount(R"({"kind": "row", "children": [{"kind": "button", "id": "first", "text": "First"}, {"kind": "button", "id": "second", "text": "Second"}]})");
    frames(2);
    EXPECT_FALSE(isFocused(*other, "second"));
}

} // namespace haylen::ui
