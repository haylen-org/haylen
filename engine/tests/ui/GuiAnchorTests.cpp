#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/AnchoredLayout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Places GUIs through anchors of the test, which put them where each test says: where they draw, how the nearer ones cover the farther ones and take the pointer, and how a hidden one draws nothing.
class GuiAnchorTest : public ::testing::Test, public test::UiFixture {
  protected:
    // An anchor that puts its GUI at a spot that the test sets and keeps the last frame that asked it.
    class FixedAnchor final : public GuiAnchor {
      public:
        explicit FixedAnchor(Spot placed) : spot(placed) {}

        [[nodiscard]] Spot locate(const Frame& frame) override {
            ++asks;
            last = frame;
            return spot;
        }

        Spot spot;
        Frame last;
        int asks = 0;
    };

    // The padding of a plate across and down and the widest it grows, in UI units.
    static constexpr math::Vec2 kPlatePadding{10.0F, 6.0F};
    static constexpr float kPlateWidth = 240.0F;

    // Mounts a button of 100 by 40 units with the id, anchored to the spot.
    std::shared_ptr<Gui> mountAnchored(const std::string& id, const std::shared_ptr<FixedAnchor>& anchor) {
        const std::string json = R"({"kind": "button", "id": ")" + id + R"(", "text": "Tag", "width": 100, "height": 40})";
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), Placement::Screen);
        gui->setAnchor(anchor);
        getUi().mount(gui);
        frames();
        return gui;
    }

    [[nodiscard]] static std::shared_ptr<FixedAnchor> at(math::Vec2 point, float distance = 1.0F) {
        return std::make_shared<FixedAnchor>(GuiAnchor::Spot{.visible = true, .point = point, .distance = distance});
    }

    // Mounts a plate of a label beside a point, as a 3D scene names what it shows: a panel that wraps the text of its label past a width, anchored by the middle of its left edge.
    std::shared_ptr<Gui> mountPlate(std::string_view text, const std::shared_ptr<FixedAnchor>& anchor) {
        core::Json label{{"kind", "label"}, {"id", "plate"}, {"text", text}, {"font", "caption"}, {"wrap", true}};
        core::Json plate{{"kind", "panel"}, {"padding", {kPlatePadding.y, kPlatePadding.x}}, {"maxWidth", kPlateWidth}, {"children", core::Json::array({label})}};
        anchor->spot.pivot = {0.0F, 0.5F};
        std::shared_ptr<Gui> gui = getUi().createGui(plate, Placement::Screen);
        gui->setAnchor(anchor);
        getUi().mount(gui);
        frames();
        return gui;
    }

    // Runs a frame and counts the instances that the 2D renderer drew in it.
    [[nodiscard]] std::size_t countInstances() {
        frames();
        return getEngine().getService<graphics2d::Renderer2D>().getStats().instances;
    }
};

TEST_F(GuiAnchorTest, PlacesAGuiWhereItsAnchorPutsIt) {
    const std::shared_ptr<FixedAnchor> anchor = at({400.0F, 300.0F});
    const std::shared_ptr<Gui> gui = mountAnchored("tag", anchor);
    EXPECT_EQ(getBounds(*gui, "tag"), (math::Rect2D{350.0F, 260.0F, 100.0F, 40.0F}));
    EXPECT_GT(anchor->asks, 0);
    EXPECT_EQ(anchor->last.display, getUi().getBackend().getDisplayRect());
    EXPECT_EQ(anchor->last.safe, getUi().getBackend().getSafeRect());

    // The GUI follows its anchor in every frame, and lays out in its placement again once it lets the anchor go.
    anchor->spot.point = {600.0F, 500.0F};
    frames();
    EXPECT_EQ(getBounds(*gui, "tag"), (math::Rect2D{550.0F, 460.0F, 100.0F, 40.0F}));
    gui->setAnchor(nullptr);
    frames();
    EXPECT_NE(getBounds(*gui, "tag").getMin(), math::Vec2(550.0F, 460.0F));
}

// A GUI that keeps to the screen stays inside the safe area while its point lies past its edge, with the room of the arrow.
TEST_F(GuiAnchorTest, KeepsAGuiOnTheEdgeOfTheSafeArea) {
    frames();
    const math::Rect2D safe = getUi().getBackend().getSafeRect();
    const std::shared_ptr<FixedAnchor> anchor = at({safe.getRight() + 5000.0F, safe.getCenter().y});
    anchor->spot.clampToScreen = true;
    anchor->spot.arrow = true;
    const std::shared_ptr<Gui> gui = mountAnchored("objective", anchor);
    EXPECT_FLOAT_EQ(getBounds(*gui, "objective").getRight(), safe.getRight() - AnchoredLayout::kArrowSize);
    EXPECT_TRUE(safe.contains(getBounds(*gui, "objective")));
}

// A GUI draws cut to the area of its viewer, so the part of it that lies past the edge of the view neither shows nor takes the pointer.
TEST_F(GuiAnchorTest, CutsAGuiToTheAreaOfItsViewer) {
    const std::shared_ptr<FixedAnchor> anchor = at({400.0F, 300.0F});
    anchor->spot.area = {400.0F, 200.0F, 300.0F, 300.0F};
    const std::shared_ptr<Gui> gui = mountAnchored("cut", anchor);
    click({370.0F, 280.0F});
    EXPECT_TRUE(getEventNames().empty());

    click({430.0F, 280.0F});
    EXPECT_EQ(findLastEvent("click").id, "cut");
}

// Anchored GUIs draw farthest first, so the nearer one covers the farther one where they overlap and takes the pointer there, whatever order they were mounted in.
TEST_F(GuiAnchorTest, DrawsNearerGuisOverFartherOnesAndGivesThemThePointer) {
    const std::shared_ptr<FixedAnchor> nearAnchor = at({400.0F, 300.0F}, 2.0F);
    const std::shared_ptr<FixedAnchor> farAnchor = at({400.0F, 300.0F}, 8.0F);
    const std::shared_ptr<Gui> nearGui = mountAnchored("near", nearAnchor);
    const std::shared_ptr<Gui> farGui = mountAnchored("far", farAnchor);
    click({400.0F, 280.0F});
    EXPECT_EQ(findLastEvent("click").id, "near");

    nearAnchor->spot.distance = 10.0F;
    frames();
    clearEvents();
    click({400.0F, 280.0F});
    EXPECT_EQ(findLastEvent("click").id, "far");
}

// A GUI whose anchor hides it, or fades it out, draws nothing and takes no pointer.
TEST_F(GuiAnchorTest, DrawsNothingWhileTheAnchorHidesTheGui) {
    const std::shared_ptr<FixedAnchor> anchor = at({400.0F, 300.0F});
    const std::shared_ptr<Gui> gui = mountAnchored("hidden", anchor);
    anchor->spot.visible = false;
    frames();
    click({400.0F, 280.0F});
    EXPECT_TRUE(getEventNames().empty());

    anchor->spot.visible = true;
    anchor->spot.opacity = 0.0F;
    frames();
    click({400.0F, 280.0F});
    EXPECT_TRUE(getEventNames().empty());

    anchor->spot.opacity = 1.0F;
    frames();
    click({400.0F, 280.0F});
    EXPECT_EQ(findLastEvent("click").id, "hidden");
}

// A GUI hidden before it ever drew has not appeared, so it keeps no frame incomplete and never holds the splash screen, and it appears in the frame it first shows in.
TEST_F(GuiAnchorTest, CompletesTheFramesWhileAGuiHiddenBeforeItDrewStaysHidden) {
    const std::shared_ptr<Gui> plain = getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Plain"})"), Placement::Screen);
    const std::shared_ptr<Gui> anchored = getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Anchored"})"), Placement::Screen);
    anchored->setAnchor(at({400.0F, 300.0F}));
    plain->setVisible(false);
    anchored->setVisible(false);
    getUi().mount(plain);
    getUi().mount(anchored);
    frames(2);
    EXPECT_TRUE(getEngine().isFrameComplete());

    anchored->setVisible(true);
    frames();
    EXPECT_FALSE(getEngine().isFrameComplete());
    frames();
    EXPECT_TRUE(getEngine().isFrameComplete());
}

// A plate gives its label at least the pixels the label measured, wherever its anchor puts it and at every scale of the UI, so the label draws as many lines as its text takes at the width the plate offers and every one of them shows. The scale of 25/24 is the one of a design of 1920 by 1080 units on a screen of 2000 by 1125 pixels, where many edges of a node lie in the middle between two pixels.
TEST_F(GuiAnchorTest, GivesTheLabelOfAPlateThePixelsItMeasuredAtEveryScale) {
    const std::array<float, 5> scales{1.0F, 25.0F / 24.0F, 1.25F, 1.5F, 3.0F};
    const std::array<std::string_view, 3> texts{"Sun", "Ball", "A light that grows weaker with the square of its distance"};
    constexpr int kSteps = 60;
    const float offeredWidth = kPlateWidth - kPlatePadding.x * 2.0F;
    for (const float scale : scales) {
        getUi().setScaling({.mode = Scaling::Mode::Design, .factor = scale});
        frames(2);
        const float density = getUi().getBackend().getDensity().x;
        for (const std::string_view text : texts) {
            const std::shared_ptr<FixedAnchor> anchor = at({300.0F, 200.0F});
            const std::shared_ptr<Gui> gui = mountPlate(text, anchor);
            for (int step = 0; step < kSteps; ++step) {
                const float shift = static_cast<float>(step) / static_cast<float>(kSteps);
                anchor->spot.point = {300.0F + shift, 200.0F + shift};
                frames();

                const std::string where = "The text \"" + std::string(text) + "\" at the scale " + std::to_string(scale) + " and the shift " + std::to_string(shift) + ".";
                LayoutContext layout(getUi().getContext());
                const math::Vec2 measured = getComponent(*gui, "plate").measure(layout, Constraints::forWidth(offeredWidth));
                const math::Rect2D label = getBounds(*gui, "plate");
                EXPECT_GE(std::round(label.width * density), std::round(measured.x * density)) << where;
                EXPECT_GE(std::round(label.height * density), std::round(measured.y * density)) << where;

                const DrawListPlayer::DrawnText drawn = findDrawnText(getUi(), text);
                const std::shared_ptr<const text::Layout> shown = drawn.family->layout(text, drawn.style);
                text::Style offered = drawn.style;
                offered.maxWidth = offeredWidth;
                EXPECT_EQ(shown->lines.size(), drawn.family->layout(text, offered)->lines.size()) << where;
                EXPECT_LE(shown->size.y, label.height + 1e-3F) << where;
            }

            EXPECT_TRUE(getUi().unmount(*gui));
        }
    }
}

TEST_F(GuiAnchorTest, RefusesAnAnchorOnAGuiOfARegion) {
    const std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Region"})"), Placement::Region);
    EXPECT_THROW(gui->setAnchor(at({0.0F, 0.0F})), std::invalid_argument);
    EXPECT_EQ(gui->getAnchor(), nullptr);
}

// A GUI that its anchor scales shrinks around its pivot, while its leader still reaches the point it names, with the dot on that point.
TEST_F(GuiAnchorTest, DrawsTheLeaderToItsPointWhileTheGuiScales) {
    const std::shared_ptr<FixedAnchor> anchor = at({400.0F, 300.0F});
    anchor->spot.scale = 0.5F;
    anchor->spot.leader = GuiAnchor::Leader{.point = {520.0F, 460.0F}};
    const std::shared_ptr<Gui> gui = mountAnchored("scaled", anchor);
    frames();

    const DrawListPlayer::Drawn drawn = inspect(getUi());
    const auto dot = std::ranges::find_if(drawn.shapes, [](const graphics2d::Shape2D& shape) { return shape.kind == graphics2d::Shape2D::Kind::Ellipse; });
    ASSERT_NE(dot, drawn.shapes.end());
    EXPECT_NEAR(dot->bounds.getCenter().x, 520.0F, 0.01F);
    EXPECT_NEAR(dot->bounds.getCenter().y, 460.0F, 0.01F);
}

// A leader draws as a line from the GUI to its point with a dot on the point, and none while the GUI slides along the edge of the safe area, where the arrow points instead.
TEST_F(GuiAnchorTest, DrawsTheLeaderOfTheSpotWhileTheGuiStaysByItsPoint) {
    const std::shared_ptr<FixedAnchor> anchor = at({400.0F, 300.0F});
    const std::shared_ptr<Gui> gui = mountAnchored("labelled", anchor);
    const std::size_t bare = countInstances();

    anchor->spot.leader = GuiAnchor::Leader{.point = {420.0F, 420.0F}};
    EXPECT_EQ(countInstances(), bare + 2);

    // A GUI that the app hides takes its leader with it.
    gui->setVisible(false);
    EXPECT_EQ(countInstances(), 0U);
    gui->setVisible(true);

    const math::Rect2D safe = getUi().getBackend().getSafeRect();
    anchor->spot.point = {safe.getRight() + 5000.0F, safe.getCenter().y};
    anchor->spot.clampToScreen = true;
    anchor->spot.arrow = false;
    EXPECT_EQ(countInstances(), bare);
}

} // namespace haylen::ui
