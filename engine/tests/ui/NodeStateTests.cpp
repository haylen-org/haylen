#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/UiFixture.hpp"
#include "ui/components/BuiltInComponents.hpp"

namespace haylen::ui {

class NodeStateTest : public ::testing::Test, public test::UiFixture {
  protected:
    using State = InteractionState::State;

    [[nodiscard]] static bool has(const Gui& gui, std::string_view id, State state) {
        return getComponent(gui, id).getInteraction().has(state);
    }

    // A column of twelve buttons in a scroll, inside a node whose children the tests build again.
    [[nodiscard]] static std::string buildList() {
        std::string buttons;
        for (int index = 0; index < 12; ++index) {
            buttons += (index > 0 ? ", " : "") + std::string(R"({"kind": "button", "id": "b)") + std::to_string(index) + R"(", "text": "Item"})";
        }

        return R"([{"kind": "scroll", "height": 200, "width": 300, "align": "start", "children": [{"kind": "column", "children": [)" + buttons + "]}]}]";
    }
};

TEST_F(NodeStateTest, MarksOnlyWhatAChangedPropertyInvalidates) {
    core::TypeRegistry types;
    ComponentRegistry registry{types, getEngine().getAssets()};
    BuiltInComponents::registerAll(registry);
    Gui gui(registry, core::Json::parse(R"({"kind": "column", "id": "page", "children": [{"kind": "label", "id": "title", "text": "Hello"}, {"kind": "label", "id": "note"}]})"));
    EXPECT_TRUE(gui.getChangedNodes().empty());

    const Component& title = getComponent(gui, "title");
    gui.set("title", core::Json{{"color", "accent"}});
    EXPECT_EQ(title.getInvalidation(), Invalidation::kPaint);
    ASSERT_EQ(gui.getChangedNodes().size(), 1U);
    EXPECT_EQ(gui.findNode(gui.getChangedNodes()[0]), &title);

    // A text lays the node out again, which repaints it, and screen readers hear the new text. The node stays listed once.
    gui.set("title", core::Json{{"text", "Goodbye"}});
    EXPECT_EQ(title.getInvalidation(), Invalidation::kPaint | Invalidation::kLayout | Invalidation::kAccessibility);
    EXPECT_EQ(gui.getChangedNodes().size(), 1U);

    const Component& note = getComponent(gui, "note");
    gui.set("note", core::Json{{"theme", "dark"}});
    EXPECT_TRUE(note.getInvalidation().has(Invalidation::kStyle));
    EXPECT_TRUE(note.getInvalidation().has(Invalidation::kLayout));
    EXPECT_EQ(gui.getChangedNodes().size(), 2U);

    gui.replaceChildren("page", core::Json::array());
    EXPECT_TRUE(gui.getRoot().getInvalidation().has(Invalidation::kStructure));
}

TEST_F(NodeStateTest, ClearsTheMarksWhenTheGuiDraws) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "title", "text": "Hello"}]})");
    frames(2);
    gui->set("title", core::Json{{"color", "accent"}});
    EXPECT_FALSE(gui->getChangedNodes().empty());
    frames(1);
    EXPECT_TRUE(getComponent(*gui, "title").getInvalidation().isEmpty());
}

TEST_F(NodeStateTest, FindsNodesByHandleUntilTheyLeave) {
    auto gui = mount(R"({"kind": "column", "id": "root", "children": [{"kind": "label", "id": "old"}]})");
    const NodeHandle old = getComponent(*gui, "old").getHandle();
    EXPECT_EQ(gui->findNode(old), &getComponent(*gui, "old"));

    gui->replaceChildren("root", core::Json::parse(R"([{"kind": "label", "id": "new"}])"));
    EXPECT_EQ(gui->findNode(old), nullptr);
    EXPECT_EQ(gui->findNode(getComponent(*gui, "new").getHandle()), &getComponent(*gui, "new"));
}

// A node that the GUI builds again in the same place goes on where the node it replaces was: its focus, the place of its scroll and the sections the person opened.
TEST_F(NodeStateTest, KeepsFocusScrollAndOpenSectionsAcrossARebuild) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "root", "children": )" + buildList() + R"(})");
    // clang-format on
    gui->command(getUi().getContext(), "b0", "focus", core::Json::object());
    frames(2);

    // The first key shows the focus ring on the focused button, and each key after it moves the focus one button down.
    for (int index = 0; index < 9; ++index) {
        key(input::Key::Down);
    }

    frames(4);
    ASSERT_TRUE(isFocused(*gui, "b8"));
    const float scrolled = getBounds(*gui, "b0").y;

    gui->replaceChildren("root", core::Json::parse(buildList()));
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "b8"));
    EXPECT_FLOAT_EQ(getBounds(*gui, "b0").y, scrolled);

    auto sections = mount(R"({"kind": "column", "id": "page", "children": [{"kind": "accordion", "id": "faq", "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}], "children": [{"kind": "label", "text": "Answer A"}, {"kind": "label", "text": "Answer B"}]}]})");
    frames(2);
    const float closed = getBounds(*sections, "faq").height;
    click({getBounds(*sections, "faq").x + 40.0F, getBounds(*sections, "faq").y + 10.0F});
    frames(2);
    const float open = getBounds(*sections, "faq").height;
    ASSERT_GT(open, closed);

    sections->replaceChildren("page", core::Json::parse(R"([{"kind": "accordion", "id": "faq", "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}], "children": [{"kind": "label", "text": "Answer A"}, {"kind": "label", "text": "Answer B"}]}])"));
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*sections, "faq").height, open);

    // Open items that the app names win over those of the node that leaves.
    sections->replaceChildren("page", core::Json::parse(R"([{"kind": "accordion", "id": "faq", "expanded": [], "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}], "children": [{"kind": "label", "text": "Answer A"}, {"kind": "label", "text": "Answer B"}]}])"));
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*sections, "faq").height, closed);
}

TEST_F(NodeStateTest, SetsTheStatesOfNodesAsTheyDraw) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "form", "children": [
        {"kind": "button", "id": "save", "text": "Save"},
        {"kind": "checkbox", "id": "remember", "text": "Remember", "checked": true},
        {"kind": "button", "id": "off", "text": "Off", "enabled": false},
        {"kind": "busyIndicator", "id": "busy"}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_TRUE(has(*gui, "remember", State::Checked));
    EXPECT_TRUE(has(*gui, "off", State::Disabled));
    EXPECT_TRUE(has(*gui, "busy", State::Loading));
    EXPECT_FALSE(has(*gui, "save", State::Hovered));

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "save").getCenter());
    frames(2);
    EXPECT_TRUE(has(*gui, "save", State::Hovered));
    EXPECT_FALSE(has(*gui, "save", State::Focused));

    gui->command(getUi().getContext(), "save", "focus", core::Json::object());
    frames(2);
    EXPECT_TRUE(has(*gui, "save", State::Focused));
    EXPECT_TRUE(has(*gui, "form", State::FocusWithin));
    EXPECT_FALSE(has(*gui, "form", State::Focused));
}

} // namespace haylen::ui
