#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Captions3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "support/DrawingScene.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics3d {

// Shows captions in a render world that a scene draws in every frame, through a view on the screen or into an image, as the views of a headset draw.
class Captions3DTest : public ::testing::Test, public test::UiFixture {
  protected:
    void SetUp() override {
        ASSERT_TRUE(getFixture().readShaders3D());
        image = getEngine().getGraphics().createRenderTarget(256, 256);
        // clang-format off
        getEngine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            if (worn) {
                engine.getFrameComposer().beginCapture(image);
            }

            engine.getService<Renderer3D>().render(world, camera);
            if (worn) {
                engine.getFrameComposer().endCapture();
            }
        }));
        // clang-format on
    }

    [[nodiscard]] std::shared_ptr<Captions3D> add(const Captions3D::Options& options) {
        std::shared_ptr<Captions3D> captions = getEngine().getService<Graphics3DPlugin>().createCaptions(options);
        world->addPart(captions);
        return captions;
    }

    // The middle of the lower edge of the captions in the world, whose panel is 0.6 meters tall before its transform.
    [[nodiscard]] math::Vec3 getFoot() const {
        return world->getInstances().transforms[0].apply({0.0F, -0.3F, 0.0F});
    }

    // The turn of the captions around the viewer from the way that a camera without a turn looks, in radians.
    [[nodiscard]] float getTurn() const {
        const math::Vec3 away = getFoot() - camera.position;
        return std::atan2(-away.x, -away.z);
    }

    [[nodiscard]] bool isShown() const {
        return world->size() > 0 && world->getInstances().visible[0] != 0;
    }

    [[nodiscard]] bool hasText(std::string_view text) {
        return std::ranges::any_of(getEngine().getAccessibility().getElements(), [text](const platform::AccessibilityElement& element) { return element.label == text; });
    }

    void turnHead(float angle) {
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), angle);
    }

    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    graphics::RenderTarget image;
    Camera3D camera;
    bool worn = false;
};

// Captions before the head of a view on the screen keep their place in its picture as the camera moves and turns, and screen readers find their text there.
TEST_F(Captions3DTest, HoldsStillInTheViewOfAScreen) {
    const std::shared_ptr<Captions3D> captions = add({});
    static_cast<void>(captions->show({.text = "The bridge is out.", .speaker = "Guard", .duration = 0.0F}));
    getEngine().getAccessibility().setTreeEnabled(true);
    frames(4);
    ASSERT_TRUE(isShown());
    EXPECT_TRUE(hasText("The bridge is out."));
    EXPECT_TRUE(hasText("Guard"));
    EXPECT_NEAR(math::Vec3::distance(getFoot(), camera.position), 2.0F, 1e-3F);
    EXPECT_LT(getFoot().y, 0.0F);
    EXPECT_NEAR(getTurn(), 0.0F, 1e-3F);

    camera.position = {3.0F, 1.0F, 0.0F};
    turnHead(1.0F);
    frames(1);
    EXPECT_NEAR(getTurn(), 1.0F, 1e-3F);
    EXPECT_NEAR(math::Vec3::distance(getFoot(), camera.position), 2.0F, 1e-3F);
}

// In a headset the captions wait while the head turns a little, glide after a larger turn until they lie ahead again, and follow at once with reduced motion.
TEST_F(Captions3DTest, FollowsTheHeadOfAHeadsetLazily) {
    worn = true;
    const std::shared_ptr<Captions3D> captions = add({.slack = 0.25F, .followTime = 0.4F});
    static_cast<void>(captions->show({.text = "Look up.", .duration = 0.0F}));
    frames(4);
    ASSERT_TRUE(isShown());
    EXPECT_NEAR(getTurn(), 0.0F, 1e-3F);

    turnHead(0.2F);
    frames(30);
    EXPECT_NEAR(getTurn(), 0.0F, 1e-3F);

    turnHead(1.0F);
    frames(2);
    EXPECT_GT(getTurn(), 0.05F);
    EXPECT_LT(getTurn(), 0.9F);
    frames(120);
    EXPECT_NEAR(getTurn(), 1.0F, 0.02F);

    getFixture().device().setAccessibilitySettings({.reducedMotion = true});
    turnHead(-1.0F);
    frames(2);
    EXPECT_NEAR(getTurn(), -1.0F, 1e-3F);
}

// Captions over a point of the world stand on it, face the viewer and keep their size in the view as the viewer steps back.
TEST_F(Captions3DTest, StandsOnAPointOfTheWorldAtOneSize) {
    const math::Vec3 point{0.5F, 0.2F, -2.0F};
    const std::shared_ptr<Captions3D> captions = add({.placement = Captions3D::Placement::World, .point = point});
    static_cast<void>(captions->show({.text = "Fresh bread!", .duration = 0.0F}));
    frames(4);
    ASSERT_TRUE(isShown());
    EXPECT_NEAR(math::Vec3::distance(getFoot(), point), 0.0F, 1e-3F);
    const auto getScale = [this] { return world->getInstances().transforms[0].applyVector({1.0F, 0.0F, 0.0F}).getLength(); };
    const float close = getScale();
    const float before = math::Vec3::distance(point, camera.position);

    camera.position = {0.0F, 0.0F, 4.0F};
    frames(1);
    EXPECT_NEAR(getScale() / close, math::Vec3::distance(point, camera.position) / before, 1e-3F);

    captions->setPoint({0.0F, 1.0F, -2.0F});
    frames(1);
    EXPECT_NEAR(getFoot().y, 1.0F, 1e-3F);
}

// An orthographic view shows the captions at one share of its height, however much of the world it shows and however far its camera stands.
TEST_F(Captions3DTest, KeepsItsSizeInAnOrthographicView) {
    camera.projection = Camera3D::Projection::Orthographic;
    camera.position = {0.0F, 0.0F, 40.0F};
    camera.orthographicSize = 10.0F;
    const auto getShare = [this] { return world->getInstances().transforms[0].applyVector({1.0F, 0.0F, 0.0F}).getLength() / camera.orthographicSize; };
    const std::shared_ptr<Captions3D> captions = add({.placement = Captions3D::Placement::World});
    static_cast<void>(captions->show({.text = "Fresh bread!", .duration = 0.0F}));
    frames(4);
    ASSERT_TRUE(isShown());
    const float share = getShare();
    EXPECT_GT(share, 0.2F);
    EXPECT_LT(share, 1.5F);

    camera.position = {0.0F, 0.0F, 80.0F};
    frames(1);
    EXPECT_NEAR(getShare(), share, 1e-3F);

    captions->setOptions({.placement = Captions3D::Placement::Head});
    camera.orthographicSize = 30.0F;
    frames(1);
    EXPECT_NEAR(getShare(), share, 1e-3F);
    EXPECT_LT(getFoot().y, -3.0F);
    EXPECT_GT(getFoot().y, -15.0F);
}

// A caption leaves after the seconds it asked for, or those that its text takes to read, and one of 0 seconds waits for the app.
TEST_F(Captions3DTest, LeavesOnceItsTimeEnds) {
    const std::shared_ptr<Captions3D> captions = add({});
    const std::uint64_t kept = captions->show({.text = "Stay close.", .duration = 0.0F});
    const std::uint64_t brief = captions->show({.text = "Now!", .duration = 0.5F});
    static_cast<void>(captions->show({.text = std::string(60, 'a')}));
    EXPECT_EQ(captions->getCount(), 3U);
    frames(45);
    EXPECT_EQ(captions->getCount(), 2U);
    EXPECT_FALSE(captions->remove(brief));
    frames(165);
    EXPECT_EQ(captions->getCount(), 2U);
    frames(45);
    EXPECT_EQ(captions->getCount(), 1U);
    EXPECT_TRUE(isShown());

    EXPECT_TRUE(captions->remove(kept));
    EXPECT_FALSE(captions->remove(kept));
    frames(2);
    EXPECT_EQ(captions->getCount(), 0U);
    EXPECT_FALSE(isShown());
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A caption past the most that show takes the place of the oldest one.
TEST_F(Captions3DTest, DropsTheOldestCaptionForANewOne) {
    const std::shared_ptr<Captions3D> captions = add({});
    const std::uint64_t first = captions->show({.text = "One", .duration = 0.0F});
    for (const char* text : {"Two", "Three", "Four"}) {
        static_cast<void>(captions->show({.text = text, .duration = 0.0F}));
    }

    EXPECT_EQ(captions->getCount(), Captions3D::kMaxShown);
    EXPECT_FALSE(captions->remove(first));
    captions->clear();
    EXPECT_EQ(captions->getCount(), 0U);
}

TEST_F(Captions3DTest, RefusesCaptionsThatNobodyReads) {
    EXPECT_THROW(static_cast<void>(add({.distance = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.elevation = 2.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.width = 3.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add({.slack = -1.0F})), std::invalid_argument);

    const std::shared_ptr<Captions3D> captions = add({});
    EXPECT_THROW(static_cast<void>(captions->show({.text = ""})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(captions->show({.text = "Late", .duration = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(captions->show({.text = "Who?", .speaker = true})), std::invalid_argument);
    EXPECT_EQ(captions->getCount(), 0U);
    EXPECT_NO_THROW(static_cast<void>(captions->show({.text = "Me."})));
}

} // namespace haylen::graphics3d
