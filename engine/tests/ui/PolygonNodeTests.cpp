#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/NodeEffect.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Mounts nodes whose boxes take a rounded polygon as their form, from their style or from their transform.
class PolygonNodeTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr std::string_view kStar = R"({"kind": "star", "points": 4, "innerRadius": 0.3})";

    // Mounts a square button in the form of a star of four points, with more of its style and of its properties after it.
    std::shared_ptr<Gui> mountStar(std::string_view style = "", std::string_view properties = "") {
        return mount(R"({"kind": "column", "padding": 100, "children": [{"kind": "button", "id": "play", "width": 120, "height": 120, "style": {"background": "accent", "polygon": )" + std::string(kStar) + std::string(style) + "}" + std::string(properties) + "}]}");
    }

    [[nodiscard]] std::string hit(const Gui& gui, math::Vec2 point) {
        const Component* node = gui.hitTest(getUi().getContext().toUi(point));
        return node != nullptr ? node->getId() : std::string();
    }

    // Returns the polygons that the shapes and the boxes of the last frame draw.
    [[nodiscard]] std::vector<std::shared_ptr<const graphics2d::PolygonShape2D>> getDrawnPolygons() {
        const DrawListPlayer::Drawn painted = inspect(getUi());
        std::vector<std::shared_ptr<const graphics2d::PolygonShape2D>> drawn;
        for (const graphics2d::Shape2D& shape : painted.shapes) {
            if (shape.polygon != nullptr) {
                drawn.push_back(shape.polygon);
            }
        }

        for (const graphics2d::DrawList2D::Box& box : painted.boxes) {
            if (box.box.polygon != nullptr) {
                drawn.push_back(box.box.polygon);
            }
        }

        return drawn;
    }

    // Returns the message of what the style is refused with, or an empty one for a style that mounts.
    [[nodiscard]] std::string refuse(const std::string& polygon) {
        try {
            static_cast<void>(mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "style": {"polygon": )" + polygon + "}}]}"));
        } catch (const std::invalid_argument& problem) {
            return problem.what();
        }

        return {};
    }
};

// A node draws in the form of its polygon and takes the pointer only inside it, so a press between two points of a star reaches what lies below.
TEST_F(PolygonNodeTest, DrawsAndTakesThePointerInItsForm) {
    const std::shared_ptr<Gui> gui = mountStar();
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);
    EXPECT_EQ(getDrawnPolygons().size(), 1U);

    const math::Rect2D bounds = getBounds(*gui, "play");
    EXPECT_EQ(hit(*gui, bounds.getCenter()), "play");
    EXPECT_EQ(hit(*gui, {bounds.getCenter().x, bounds.y + 12.0F}), "play");
    EXPECT_EQ(hit(*gui, bounds.getMin() + math::Vec2{12.0F, 12.0F}), "");

    gui->set("play", {{"style", {{"polygon", "none"}}}});
    frames(2);
    EXPECT_TRUE(getDrawnPolygons().empty());
    EXPECT_EQ(hit(*gui, bounds.getMin() + math::Vec2{12.0F, 12.0F}), "play");
}

// A change of state morphs the polygon of a style into the one of the state over the transition of its radius, from the form that shows when the change turns back.
TEST_F(PolygonNodeTest, MorphsBetweenTheStatesOfItsStyle) {
    const std::shared_ptr<Gui> gui = mountStar(R"(, "transition": {"duration": 0.2, "easing": [0, 0, 1, 1]}, "hovered": {"polygon": {"kind": "circle"}})");
    frames(2);
    const math::Vec2 center = getBounds(*gui, "play").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames(5);
    const std::vector<std::shared_ptr<const graphics2d::PolygonShape2D>> moving = getDrawnPolygons();
    ASSERT_EQ(moving.size(), 1U);
    EXPECT_TRUE(moving.front()->isMorph());
    EXPECT_GT(moving.front()->getProgress(), 0.1F);
    EXPECT_LT(moving.front()->getProgress(), 0.9F);

    frames(20);
    const graphics2d::PolygonShape2D circle(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Circle}));
    ASSERT_EQ(getDrawnPolygons().size(), 1U);
    const math::Rect2D area{0.0F, 0.0F, 120.0F, 120.0F};
    for (const math::Vec2 point : {math::Vec2{30.0F, 30.0F}, math::Vec2{10.0F, 10.0F}, math::Vec2{60.0F, 4.0F}}) {
        EXPECT_EQ(getDrawnPolygons().front()->contains(area, point), circle.contains(area, point));
    }

    EXPECT_EQ(getEngine().getError(), nullptr);
}

// The transform of a node takes a morph over the style, whose progress animates without recording the node or laying the GUI out again.
TEST_F(PolygonNodeTest, FollowsTheMorphOfItsTransformWithoutAllocating) {
    const std::shared_ptr<Gui> gui = mountStar();
    frames(2);
    const auto morph = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 4, .innerRadius = 0.3F}), math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Rectangle}));
    const std::shared_ptr<Transform> transform = getComponent(*gui, "play").getTransform();
    transform->polygon = morph;
    frames(2);
    ASSERT_EQ(getDrawnPolygons().size(), 1U);
    EXPECT_EQ(getDrawnPolygons().front(), morph);

    const math::Vec2 corner = getBounds(*gui, "play").getMin() + math::Vec2{12.0F, 12.0F};
    EXPECT_EQ(hit(*gui, corner), "");
    morph->setProgress(1.0F);
    frames(1);
    EXPECT_EQ(hit(*gui, corner), "play");

    // The first turns over the way give the storage of every step its size.
    for (int step = 0; step < 60; ++step) {
        morph->setProgress(static_cast<float>(step % 20) / 20.0F);
        frames(1);
    }

    const test::AllocationTracker tracker;
    for (int step = 0; step < 20; ++step) {
        morph->setProgress(static_cast<float>(step) / 20.0F);
        frames(1);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    transform->polygon.reset();
    frames(2);
    EXPECT_NE(getDrawnPolygons().front(), morph);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A node that clips to its shape cuts what it holds to its polygon, for the eye and for the pointer.
TEST_F(PolygonNodeTest, CutsItsContentToItsForm) {
    // clang-format off
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "padding": 100, "children": [
        {"kind": "column", "id": "photo", "width": 120, "height": 120, "style": {"clip": "shape", "polygon": {"kind": "star", "points": 4, "innerRadius": 0.3}}, "children": [
            {"kind": "button", "id": "inside", "width": 120, "height": 120}
        ]}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);
    const std::span<const std::shared_ptr<const NodeEffect>> effects = getUi().getBackend().getEffects();
    ASSERT_EQ(effects.size(), 1U);
    EXPECT_NE(effects.front()->shape.polygon, nullptr);

    const math::Rect2D bounds = getBounds(*gui, "photo");
    EXPECT_EQ(hit(*gui, bounds.getCenter()), "inside");
    EXPECT_EQ(hit(*gui, bounds.getMin() + math::Vec2{12.0F, 12.0F}), "");
}

// The focus ring runs around the polygon of the node that has the focus.
TEST_F(PolygonNodeTest, RunsTheFocusRingAroundItsForm) {
    static_cast<void>(mountStar("", R"(, "autofocus": true)"));
    key(input::Key::Right);
    frames(2);
    const math::Color focus = getUi().getTheme().getColor(Theme::Color::Focus);
    EXPECT_TRUE(std::ranges::any_of(inspect(getUi()).boxes, [focus](const graphics2d::DrawList2D::Box& drawn) { return drawn.box.polygon != nullptr && drawn.box.outline.color == focus && drawn.box.outline.width > 0.0F; }));
}

TEST_F(PolygonNodeTest, TellsWhatAPolygonOfAStyleLacks) {
    EXPECT_EQ(refuse(R"({"points": 6, "rounding": 0.2})"), "");
    EXPECT_NE(refuse("4").find("polygon"), std::string::npos);
    EXPECT_NE(refuse(R"({"kind": "blob"})").find("must name its kind"), std::string::npos);
    EXPECT_NE(refuse(R"({"sides": 6})").find("sides"), std::string::npos);
    EXPECT_NE(refuse(R"({"points": 2})").find("3 to 128"), std::string::npos);
    EXPECT_NE(refuse(R"({"start": {"points": 6}})").find("\"start\" and \"finish\""), std::string::npos);
    EXPECT_NE(refuse(R"({"kind": "custom", "vertices": [{"x": 0}]})").find("vert"), std::string::npos);
}

} // namespace haylen::ui
