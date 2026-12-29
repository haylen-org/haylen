#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"
#include "ui/components/BuiltInComponents.hpp"
#include "ui/components/inputs/Slider.hpp"
#include "ui/components/text/Label.hpp"

namespace haylen::ui {

class GuiTest : public ::testing::Test {
  protected:
    GuiTest() {
        BuiltInComponents::addAll(registry);
    }

    [[nodiscard]] Gui gui(const std::string& json) const {
        return Gui(registry, core::Json::parse(json));
    }

    // Runs an action that should fail and returns the message it failed with.
    [[nodiscard]] static std::string captureError(const std::function<void()>& action) {
        try {
            action();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    // A composite kind whose one child is a label that shows its title.
    class Nameplate final : public Component {
      public:
        static void describe(KindBuilder<Nameplate>& builder) {
            builder.name("Nameplate");
            builder.property<&Nameplate::title>("title", {.invalidation = Invalidation::kLayout});
        }

        [[nodiscard]] std::size_t getChildLimit() const noexcept override {
            return 1;
        }
        [[nodiscard]] bool isComposite() const noexcept override {
            return true;
        }
        [[nodiscard]] core::Json makeChildren() override {
            return core::Json::array({core::Json{{"kind", "label"}, {"id", "plateTitle"}, {"text", title}}});
        }

        std::string title;

      protected:
        [[nodiscard]] math::Vec2 measureContent(LayoutContext&, const Constraints&) override {
            return {};
        }
        void render(Context& context, const math::Rect2D&) override {
            drawChildren(context);
        }
    };

    // A kind that prepares itself before the GUIs draw, as a collection does.
    class Shelf final : public Component {
      public:
        static void describe(KindBuilder<Shelf>& builder) {
            builder.name("Shelf");
        }

        [[nodiscard]] bool hasPreparation() const noexcept override {
            return true;
        }

      protected:
        [[nodiscard]] math::Vec2 measureContent(LayoutContext&, const Constraints&) override {
            return {};
        }
        void render(Context&, const math::Rect2D&) override {}
    };

    [[nodiscard]] static core::Json makeShelves(const std::string& name, int count) {
        core::Json page = core::Json::array();
        for (int index = 0; index < count; ++index) {
            page.push_back({{"kind", "shelf"}, {"id", name + std::to_string(index)}});
        }

        return page;
    }

    // The least time of the processor, in seconds, that a page of shelves takes to give way to another one, out of a few tries, so what else the machine runs counts little.
    [[nodiscard]] double timePageOfShelves(int count) const {
        Gui screen(registry, core::Json{{"kind", "column"}, {"id", "pages"}, {"children", makeShelves("first", count)}});
        const std::array<core::Json, 2> pages{makeShelves("second", count), makeShelves("third", count)};
        double least = std::numeric_limits<double>::max();
        for (std::size_t turn = 0; turn < 6; ++turn) {
            const std::clock_t start = std::clock();
            static_cast<void>(screen.replaceChildren("pages", pages[turn % 2]));
            least = std::min(least, static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC);
        }

        return least;
    }

    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry{types, fixture.engine().getAssets()};
};

TEST_F(GuiTest, BuildsTreesWithUniqueIds) {
    // clang-format off
    Gui menu = gui(R"({"kind": "column", "id": "root", "gap": 8, "children": [
        {"kind": "label", "id": "title", "text": "Haylen Island", "font": "title"},
        {"kind": "row", "children": [{"kind": "button", "id": "play", "text": "Play", "variant": "primary"}]}
    ]})");
    // clang-format on
    EXPECT_EQ(menu.getRoot().getKind(), "column");
    EXPECT_EQ(test::UiFixture::getComponent(menu, "play").getKind(), "button");
    EXPECT_EQ(menu.find("missing"), nullptr);
    const std::optional<core::Json> title = menu.getProperties("title");
    ASSERT_TRUE(title.has_value());
    EXPECT_EQ(title->at("text"), "Haylen Island");
    EXPECT_EQ(title->at("font"), "title");
    EXPECT_EQ(title->at("visible"), true);
    EXPECT_FALSE(menu.getProperties("missing").has_value());
    EXPECT_EQ(menu.getPlacement(), Placement::Safe);
    EXPECT_TRUE(menu.isVisible());
    menu.setVisible(false);
    EXPECT_FALSE(menu.isVisible());

    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"kind": "column", "children": [{"kind": "label", "id": "a"}, {"kind": "label", "id": "a"}]})")); }).find("used more than once"), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"kind": "spaceship"})")); }).find("no UI component kind named \"spaceship\""), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"text": "no kind"})")); }).find("needs a kind"), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"([1, 2])")); }).find("must be an object"), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"kind": "label", "id": ""})")); }).find("non-empty string"), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"kind": "label", "children": [{"kind": "label"}]})")); }).find("at most 0 children"), std::string::npos);
    EXPECT_NE(captureError([&] { static_cast<void>(gui(R"({"kind": "column", "children": {"kind": "label"}})")); }).find("must be a list"), std::string::npos);

    // A GUI holds 64 levels, the root included.
    // clang-format off
    const auto nested = [](int levels) {
        std::string tree = R"({"kind": "label"})";
        for (int level = 1; level < levels; ++level) {
            tree = R"({"kind": "stack", "children": [)" + tree + "]}";
        }

        return tree;
    };
    // clang-format on
    EXPECT_NO_THROW(static_cast<void>(gui(nested(64))));
    EXPECT_NE(captureError([&] { static_cast<void>(gui(nested(65))); }).find("limited to 64 levels"), std::string::npos);
}

TEST_F(GuiTest, PatchesPropertiesAtomically) {
    Gui form = gui(R"({"kind": "column", "children": [{"kind": "slider", "id": "volume", "min": 0, "max": 1, "value": 0.5}, {"kind": "touchButton", "id": "attack", "action": "attack"}]})");

    form.set("volume", core::Json{{"value", 0.25}, {"showValue", true}});
    const std::optional<core::Json> volume = form.getProperties("volume");
    ASSERT_TRUE(volume.has_value());
    EXPECT_EQ(volume->at("min"), 0.0);
    EXPECT_EQ(volume->at("max"), 1.0);
    EXPECT_EQ(volume->at("value"), 0.25);
    EXPECT_EQ(volume->at("showValue"), true);

    // Checking the merged state lets a patch leave out required properties and still catches values that clash with earlier ones.
    form.set("attack", core::Json{{"size", 90}});
    EXPECT_NE(captureError([&] { form.set("volume", core::Json{{"min", 2}}); }).find("The property \"min\" of a \"slider\" must be smaller than \"max\"."), std::string::npos);
    const std::optional<core::Json> kept = form.getProperties("volume");
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(kept->at("min"), 0.0);
    EXPECT_NE(captureError([&] { form.set("volume", core::Json{{"value", "loud"}}); }).find("The property \"value\" of a \"slider\" must be a number."), std::string::npos);
    EXPECT_NE(captureError([&] { form.set("volume", core::Json{{"colour", "red"}}); }).find("The property \"colour\" of a \"slider\" does not exist."), std::string::npos);
    EXPECT_NE(captureError([&] { form.set("volume", core::Json{{"kind", "label"}}); }).find("without \"kind\", \"id\" or \"children\""), std::string::npos);
    EXPECT_NE(captureError([&] { form.set("nothing", core::Json::object()); }).find("no node with the id \"nothing\""), std::string::npos);
}

TEST_F(GuiTest, ReplacesChildrenAndTheirIds) {
    Gui list = gui(R"({"kind": "column", "id": "list", "children": [{"kind": "label", "id": "first"}, {"kind": "label", "id": "keep"}]})");
    list.replaceChildren("list", core::Json::parse(R"([{"kind": "label", "id": "first"}, {"kind": "label", "id": "second", "text": "two"}])"));
    EXPECT_NE(list.find("second"), nullptr);
    EXPECT_EQ(list.find("keep"), nullptr);
    EXPECT_FALSE(list.getProperties("keep").has_value());
    const std::optional<core::Json> second = list.getProperties("second");
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->at("text"), "two");
    EXPECT_EQ(list.getRoot().getChildren().size(), 2U);

    EXPECT_NE(captureError([&] { list.replaceChildren("list", core::Json::parse(R"([{"kind": "label", "id": "list"}])")); }).find("used more than once"), std::string::npos);
    EXPECT_NE(list.find("second"), nullptr);
    EXPECT_NE(captureError([&] { list.replaceChildren("second", core::Json::parse(R"([{"kind": "label"}])")); }).find("at most 0 children"), std::string::npos);
    EXPECT_NE(captureError([&] { list.replaceChildren("list", core::Json::object()); }).find("list of nodes"), std::string::npos);
}

TEST_F(GuiTest, MakesTheChildrenOfACompositeKindFromItsProperties) {
    registry.add<Nameplate>("nameplate");
    Gui card = gui(R"({"kind": "column", "children": [{"kind": "nameplate", "id": "plate", "title": "Ada"}]})");
    const std::optional<core::Json> shown = card.getProperties("plateTitle");
    ASSERT_TRUE(shown.has_value());
    EXPECT_EQ(shown->at("text"), "Ada");

    card.set("plate", core::Json{{"title", "Grace"}});
    const std::optional<core::Json> changed = card.getProperties("plateTitle");
    ASSERT_TRUE(changed.has_value());
    EXPECT_EQ(changed->at("text"), "Grace");
    EXPECT_EQ(test::UiFixture::getComponent(card, "plate").getChildren().size(), 1U);

    const std::string refused = "The component kind \"nameplate\" makes the children of its nodes from their properties, so its node takes no \"children\".";
    EXPECT_EQ(captureError([&] { static_cast<void>(gui(R"({"kind": "nameplate", "children": [{"kind": "label"}]})")); }), refused);
    EXPECT_EQ(captureError([&] { card.replaceChildren("plate", core::Json::array()); }), refused);
}

// New children start at the level of the node they join and count with every node of the GUI, so no series of replaces grows it past its limits.
TEST_F(GuiTest, ReplacesChildrenWithinTheLimitsOfTheGui) {
    const auto column = [](std::size_t id) { return core::Json::array({core::Json{{"kind", "column"}, {"id", std::to_string(id)}}}); };
    Gui chain = gui(R"({"kind": "column", "id": "0"})");
    for (std::size_t depth = 1; depth < Gui::kMaxDepth; ++depth) {
        chain.replaceChildren(std::to_string(depth - 1), column(depth));
    }

    EXPECT_NE(captureError([&] { chain.replaceChildren(std::to_string(Gui::kMaxDepth - 1), column(Gui::kMaxDepth)); }).find("limited to 64 levels"), std::string::npos);

    // clang-format off
    const auto labels = [](std::size_t count, bool named) {
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < count; ++index) {
            list.push_back(named ? core::Json{{"kind", "label"}, {"id", "row" + std::to_string(index)}} : core::Json{{"kind", "label"}});
        }

        return list;
    };
    // clang-format on
    Gui rows = gui(R"({"kind": "column", "id": "list"})");
    rows.replaceChildren("list", labels(12000, true));
    EXPECT_NO_THROW(rows.replaceChildren("list", labels(12000, true))) << "The replaced rows leave room for the new ones.";

    Gui screen = gui(R"({"kind": "column", "children": [{"kind": "column", "id": "plain"}, {"kind": "column", "id": "named"}]})");
    screen.replaceChildren("plain", labels(12000, false));
    EXPECT_NE(captureError([&] { screen.replaceChildren("named", labels(8000, false)); }).find("20000 nodes"), std::string::npos) << "Nodes without ids count too.";
}

// A change of one child allocates on a screen of thousands of nodes what it allocates on a small one, and tells which ids left.
TEST_F(GuiTest, ReplacesOneChildForTheSameCostOnEveryScreen) {
    std::array<std::size_t, 2> allocated{};
    std::size_t place = 0;
    for (const int count : {50, 5000}) {
        core::Json labels = core::Json::array();
        for (int index = 0; index < count; ++index) {
            labels.push_back({{"kind", "label"}, {"id", "row" + std::to_string(index)}});
        }

        const core::Json slot{{"kind", "column"}, {"id", "slot"}, {"children", core::Json::array({core::Json{{"kind", "label"}, {"id", "old"}}, core::Json{{"kind", "label"}, {"id", "kept"}}})}};
        Gui screen(registry, core::Json{{"kind", "column"}, {"children", core::Json::array({core::Json{{"kind", "column"}, {"children", labels}}, slot})}});
        const core::Json children = core::Json::array({core::Json{{"kind", "label"}, {"id", "new"}}, core::Json{{"kind", "label"}, {"id", "kept"}}});

        // The first change grows the storage that the next ones reuse.
        static_cast<void>(screen.replaceChildren("slot", slot.at("children")));
        const test::AllocationTracker tracker;
        const std::vector<std::string> left = screen.replaceChildren("slot", children);
        allocated[place++] = tracker.getAllocations();
        EXPECT_EQ(left, std::vector<std::string>{"old"});
        EXPECT_EQ(screen.find("old"), nullptr);
        EXPECT_NE(screen.find("kept"), nullptr);
    }

    EXPECT_EQ(allocated[0], allocated[1]);
}

// Ten times the nodes that prepare themselves take about ten times the time, and a search of each one among those that leave would take a hundred times.
TEST_F(GuiTest, ReplacesAPageOfNodesThatPrepareForTheCostOfEachOne) {
    registry.add<Shelf>("shelf");
    EXPECT_LT(timePageOfShelves(18000), timePageOfShelves(1800) * 25.0);
}

TEST_F(GuiTest, ReadsPropertyValuesStrictly) {
    // clang-format off
    Gui sample = gui(R"({"kind": "column", "children": [
        {"kind": "label", "id": "count", "text": 42, "width": "auto", "minWidth": 10, "align": "center", "tooltip": {"key": "hint", "arguments": {"n": 1}}},
        {"kind": "column", "id": "padded", "padding": [4, 8], "gap": 2, "justify": "spaceBetween"},
        {"kind": "divider", "id": "line", "color": "borderStrong"},
        {"kind": "label", "id": "outlined", "outline": "#FF000000", "outlineWidth": 3},
        {"kind": "label", "id": "golden", "gradient": {"colors": ["#FFFFE9A0", "#FFC8861E"]}},
        {"kind": "label", "id": "banded", "gradient": {"stops": [[0, "#FFFFFFFF"], [0.5, "#FF808080"]], "angle": 0}}
    ]})");
    // clang-format on
    EXPECT_EQ(test::UiFixture::getComponent(sample, "count").getAlignment(), Alignment::Center);
    EXPECT_EQ(test::UiFixture::getComponent(sample, "count").getCommon().tooltip.key, "hint");
    EXPECT_EQ(test::UiFixture::getComponent(sample, "count").getCommon().tooltip.arguments, core::Variant::fromMap({{"n", core::Variant::fromInteger(1)}}));
    EXPECT_FALSE(test::UiFixture::getComponent(sample, "count").getCommon().width.has_value());
    EXPECT_EQ(test::UiFixture::getComponent(sample, "line").getRowAlignment(), Alignment::Center);

    const auto invalid = [&](const std::string& json) { return captureError([&] { static_cast<void>(gui(json)); }); };
    EXPECT_NE(invalid(R"({"kind": "label", "width": -3})").find("The property \"width\" of a \"label\" must be a non-negative number or \"auto\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "align": "middle"})").find("The property \"align\" of a \"label\" must be \"start\", \"center\", \"end\", \"stretch\" or \"baseline\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "visible": "yes"})").find("The property \"visible\" of a \"label\" must be \"true\" or \"false\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "color": "purple"})").find("must name a theme color"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "outline": "dark"})").find("must be a color"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": "#FFFFFFFF"})").find("The property \"gradient\" of a \"label\" must be a table with \"colors\" or \"stops\""), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": {"colors": ["#FFFFFFFF"], "kind": "radial"}})").find("has the unknown key \"kind\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": {"colors": ["a", "b", "c", "d", "e"]}})").find("holds from 1 to 4 colors."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": {"stops": [[0.9, "#FFFFFFFF"], [0.1, "#FF000000"]]}})").find("needs offsets from 0 to 1 in increasing order."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": {"stops": ["#FFFFFFFF", "#FF000000"]}})").find("lists its stops as pairs of an offset and a color"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "gradient": {"colors": ["#FFFFFFFF"], "angle": "up"}})").find("needs an angle in radians."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "text": ["a"]})").find("The property \"text\" of a \"label\" must be text"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "text": {"arguments": {}}})").find("needs a translation key"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "column", "padding": [1, 2, 3]})").find("one, two or four non-negative numbers"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "grid", "columns": 1.5})").find("The property \"columns\" of a \"grid\" must be a whole number."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "grid", "columns": 0})").find("The property \"columns\" of a \"grid\" must be from 1 to 64."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "image", "minWidth": -1})").find("The property \"minWidth\" of an \"image\" must be at least 0."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "label", "font": "tiny"})").find("The property \"font\" of a \"label\" must be \"body\", \"caption\", \"button\", \"heading\", \"title\" or \"monospace\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "list", "items": [{"id": "a"}, {"id": "a"}]})").find("The property \"items\" of a \"list\" uses the item id \"a\" more than once."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "list", "items": [{"text": "no id"}]})").find("needs a non-empty id"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "list", "items": [{"id": "a", "children": []}]})").find("The property \"items\" of a \"list\" cannot nest items, which only a tree does."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "tree", "items": [{"id": "a", "children": 3}]})").find("The property \"items.children\" of a \"tree\" must be a list of items."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "list", "items": [{"id": "a", "icon": "x"}]})").find("Unknown key \"icon\" in \"list.items\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "table", "columns": [{"align": "middle"}]})").find("has an \"align\" other than \"start\""), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "table", "columns": [{"id": "a"}]})").find("Unknown key \"id\" in \"table.columns\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "table", "rows": [{"id": "a", "cells": []}, {"id": "a", "cells": []}]})").find("The property \"rows\" of a \"table\" uses the row id \"a\" more than once."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "table", "columns": [{"text": "Name"}], "rows": [{"id": "a", "cells": ["Ana", 12]}]})").find("The property \"rows\" of a \"table\" gives the row \"a\" 2 cells for 1 columns."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "dialog", "buttons": [{"id": "ok", "variant": "huge"}]})").find("The property \"buttons\" of a \"dialog\" has a variant other than \"default\", \"primary\", \"destructive\", \"toolbar\", \"icon\" or \"link\"."), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "touchStick"})").find("The property \"action\" of a \"touchStick\" names the virtual stick"), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "numberField", "min": 5, "max": 1})").find("must not be greater than \"max\""), std::string::npos);
    EXPECT_NE(invalid(R"({"kind": "tree", "expanded": [1]})").find("list of item ids"), std::string::npos);
}

// Children that replace the same children draw the frame they arrive in as the old ones did, laid out and with their pictures and text, so a screen that rebuilds its content never blinks.
TEST(GuiReplaceTest, DrawsReplacedChildrenInTheFrameTheyArrive) {
    test::UiFixture ui;
    // clang-format off
    const std::string rows = R"([
        {"kind": "label", "text": "Your home", "font": "title"},
        {"kind": "card", "children": [{"kind": "row", "children": [{"kind": "label", "text": "Central", "grow": 1}, {"kind": "badge", "text": "Online"}]}]},
        {"kind": "toggle", "text": "Lights", "checked": true},
        {"kind": "progress", "value": 0.4},
        {"kind": "button", "text": "Refresh", "align": "stretch"},
        {"kind": "textField", "value": "Kitchen"}
    ])";
    // clang-format on
    auto gui = ui.mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 500, "children": [{"kind": "column", "id": "content", "children": )" + rows + "}]}");
    ui.frames(30);

    const ui::Backend& backend = ui.getUi().getBackend();
    // clang-format off
    const auto capture = [&backend] {
        const ui::DrawListPlayer::Drawn frame = backend.inspect();
        std::vector<std::string> drawn;
        for (const graphics2d::Shape2D& shape : frame.shapes) {
            drawn.push_back("shape " + std::to_string(shape.bounds.x) + " " + std::to_string(shape.bounds.y) + " " + std::to_string(shape.bounds.width) + " " + std::to_string(shape.bounds.height) + " " + shape.color.toHex());
        }

        for (const ui::DrawListPlayer::DrawnText& text : frame.texts) {
            drawn.push_back("text " + text.content + " " + std::to_string(text.origin.x) + " " + std::to_string(text.origin.y));
        }

        return drawn;
    };
    // clang-format on
    const std::vector<std::string> steady = capture();
    gui->replaceChildren("content", core::Json::parse(rows));
    ui.frames(1);
    EXPECT_EQ(capture(), steady);
}

TEST(ComponentRegistryTest, CreatesRegisteredKinds) {
    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry(types, fixture.engine().getAssets());
    BuiltInComponents::addAll(registry);
    const std::vector<std::string> expected{
        "accordion", "alert", "avatar", "badge", "busyIndicator", "button", "card", "carousel", "chart", "checkbox", "chip", "circularProgress", "codeEditor", "collection", "colorField", "column", "combo", "commandPalette", "contextMenu", "dataGrid", "datePicker", "dialog", "divider", "emptyState", "filePreview", "filterField", "form", "formField", "grid", "icon", "image", "imageButton", "imageView", "inspector", "keyCapture", "label", "list", "menuButton", "nativeView", "numberField", "pageHeader", "panel", "playArea", "progress", "radioGroup", "rangeSlider", "richText", "richTextEditor", "row", "runtimeView", "safeArea", "scroll", "secretField", "sectionTitle", "segmentedControl", "settingsActions", "settingsForm", "settingsRow", "slider", "slotGrid", "soundView", "spacer", "splitter", "stack", "statusIndicator", "stepper", "table", "tabs", "textArea", "textEditor", "textField", "timePicker", "timeline", "toggle", "touchButton", "touchStick", "tree", "treeTable", "videoView", "window",
    };
    EXPECT_EQ(registry.getKinds(), expected);
    EXPECT_TRUE(registry.contains("button"));
    EXPECT_EQ(registry.create("button")->getKind(), "button");
    EXPECT_THROW(registry.add<Label>("button"), std::invalid_argument);
    EXPECT_THROW(registry.add<Label>(""), std::invalid_argument);
}

// Every kind registers its C++ type, its events and its properties in the type registry, with the values of a new node as their defaults, so tools find them by name.
TEST(ComponentRegistryTest, DescribesEveryKindInTheTypeRegistry) {
    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry(types, fixture.engine().getAssets());
    BuiltInComponents::addAll(registry);
    for (const std::string& kind : registry.getKinds()) {
        const KindDescriptor* descriptor = registry.findKind(kind);
        ASSERT_NE(descriptor, nullptr);
        EXPECT_EQ(descriptor->getBase(), &registry.getCommon());
        EXPECT_EQ(types.find(descriptor->getType().getName()), &descriptor->getType());
        EXPECT_EQ(registry.create(kind)->getKindDescriptor().getName(), kind);
        for (const core::TypeDescriptor* event : descriptor->getEvents()) {
            EXPECT_EQ(event->getCategory(), core::TypeDescriptor::Category::Event);
        }
    }

    const KindDescriptor* slider = registry.findKind("slider");
    ASSERT_NE(slider, nullptr);
    EXPECT_EQ(std::vector<std::string>(slider->getParts().begin(), slider->getParts().end()), (std::vector<std::string>{"focusRing", "track", "fill", "knob"}));
    const core::TypeDescriptor::Property* value = slider->getType().findProperty("value");
    ASSERT_NE(value, nullptr);
    EXPECT_TRUE(value->getFlags().animate);
    const core::TypeDescriptor::Property* maximum = slider->getType().findProperty("max");
    ASSERT_NE(maximum, nullptr);
    ASSERT_TRUE(maximum->getDefaultValue().has_value());
    EXPECT_DOUBLE_EQ(maximum->getDefaultValue()->getNumber(), 1.0);
    const core::TypeDescriptor::Property* visible = slider->getType().findProperty("visible");
    ASSERT_NE(visible, nullptr);
    EXPECT_EQ(&visible->getOwner(), &registry.getCommon().getType());
}

TEST(UiTest, RequiresAStartedEngine) {
    ui::Ui plugin;
    EXPECT_THROW(static_cast<void>(plugin.getBackend()), std::logic_error);
    EXPECT_THROW(static_cast<void>(plugin.getContext()), std::logic_error);
    EXPECT_THROW(plugin.mount(plugin.createGui(core::Json::parse(R"({"kind": "label", "text": "Idle"})"))), std::logic_error);

    // A theme chosen before the UI starts is the theme it starts with.
    plugin.setTheme("light");
    EXPECT_EQ(plugin.getTheme().getName(), "light");
}

TEST(UiTest, UnmountsAGuiWhoseOwnerEndedAtTheNextUpdate) {
    test::EngineFixture fixture;
    ui::Ui& plugin = fixture.engine().getService<ui::Ui>();
    core::LifetimeSource owner;
    const std::shared_ptr<Gui> owned = plugin.createGui(core::Json::parse(R"({"kind": "label", "text": "Owned"})"));
    const std::shared_ptr<Gui> kept = plugin.createGui(core::Json::parse(R"({"kind": "label", "text": "Kept"})"));
    plugin.mount(owned, {.owner = owner.getLifetime()});
    plugin.mount(kept);
    fixture.frames(1);
    EXPECT_TRUE(plugin.isMounted(*owned));

    owner.end();
    fixture.frames(1);
    EXPECT_FALSE(plugin.isMounted(*owned));
    EXPECT_TRUE(plugin.isMounted(*kept));
}

// A tween reaches a property of a node by its name through the type registry, and the node takes the values as a change of its GUI, which keeps the value inside the range of the slider.
TEST(ComponentTweenTest, AnimatesAPropertyOfANodeByItsName) {
    test::UiFixture ui;
    const std::shared_ptr<Gui> form = ui.mount(R"({"kind": "column", "children": [{"kind": "slider", "id": "volume", "min": 0, "max": 10, "value": 0}]})");
    auto& slider = dynamic_cast<Slider&>(test::UiFixture::getComponent(*form, "volume"));
    const core::TypeDescriptor& type = slider.getKindDescriptor().getType();

    auto tween = std::make_shared<core::PropertyTween>(0.5F);
    tween->addTrack(core::PropertyTrack::forProperty(type, &slider, "value", slider.getLifetime(), core::TweenProperty::to(core::Variant::fromNumber(8.0))));
    ui.getEngine().getService<core::TweenManager>().add(tween);
    ui.frames(40);
    EXPECT_EQ(form->getProperties("volume")->at("value"), 8.0);

    const core::TypeDescriptor::Property* maximum = type.findProperty("max");
    ASSERT_NE(maximum, nullptr);
    EXPECT_THROW(maximum->write(&slider, core::Variant::fromNumber(-5.0)), std::invalid_argument);
    EXPECT_EQ(form->getProperties("volume")->at("max"), 10.0);
    maximum->write(&slider, core::Variant::fromNumber(4.0));
    EXPECT_EQ(form->getProperties("volume")->at("value"), 4.0);
}

} // namespace haylen::ui
