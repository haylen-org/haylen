#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingNativeViews.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A page with a native view that comes over a menu and leaves again. The view lies over the images that a transition draws, so the engine alone can move, clip and fade it with its scene.
class NativeViewSceneTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Kind = graphics2d::SceneTransition2D::Kind;

    // What the platform heard of the view in one frame of a transition.
    struct Shown {
        bool visible = false;
        float opacity = 0.0F;
        float left = 0.0F;
        math::Rect2D clip;
    };

    static constexpr float kSeconds = 0.5F;
    static constexpr int kMostFrames = 120;

    NativeViewSceneTest() : NativeViewSceneTest(std::make_shared<test::RecordingNativeViews>()) {}

    [[nodiscard]] core::SceneManager& getScenes() {
        return getEngine().getService<core::SceneManager>();
    }

    [[nodiscard]] math::Rect2D getScreen() {
        return getEngine().getService<graphics::Viewport>().getPixelRect();
    }

    [[nodiscard]] static core::SceneManager::Transition make(Kind kind, scenes::Direction direction = scenes::Direction::Left) {
        return {.duration = kSeconds, .effect = std::make_shared<graphics2d::SceneTransition2D>(kind, core::TransitionEffect::Options{.direction = direction})};
    }

    // Opens the page through a transition, or leaves it, and returns what the view showed in every frame until the transition ended.
    [[nodiscard]] std::vector<Shown> open(core::SceneManager::Transition transition) {
        getScenes().push(page, {.transition = std::move(transition)});
        return play();
    }
    [[nodiscard]] std::vector<Shown> leave(core::SceneManager::Transition transition) {
        getScenes().pop(std::move(transition));
        return play();
    }

    [[nodiscard]] Shown getShown() const {
        if (views->getViews().empty()) {
            return {};
        }

        const platform::NativeViewClient::Frame& frame = views->getLast().getFrame();
        return {.visible = frame.visible, .opacity = frame.opacity, .left = frame.translation.x + frame.rect.x * frame.linear.x, .clip = frame.clip};
    }

    std::shared_ptr<test::RecordingNativeViews> views;
    std::shared_ptr<test::DrawingScene> page;

  private:
    explicit NativeViewSceneTest(std::shared_ptr<test::RecordingNativeViews> made) : test::UiFixture(makeEngine(made)), views(std::move(made)) {
        views->addView("map");
        getScenes().push(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
        frames(2);
        page = std::make_shared<test::DrawingScene>([](core::Engine&) {});
        getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "column", "padding": 40, "children": [{"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 200, "height": 100}]})"), Placement::Screen), {.scene = page});
    }

    [[nodiscard]] static std::unique_ptr<test::EngineFixture> makeEngine(const std::shared_ptr<test::RecordingNativeViews>& made) {
        test::EngineFixture::Options options;
        options.nativeViews = made;
        return std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, std::move(options));
    }

    [[nodiscard]] std::vector<Shown> play() {
        std::vector<Shown> shown;
        for (int frame = 0; frame < kMostFrames; ++frame) {
            frames();
            if (!getScenes().isTransitioning() && frame > 0) {
                break;
            }

            shown.push_back(getShown());
        }

        EXPECT_FALSE(getScenes().isTransitioning()) << "The transition did not end within " << kMostFrames << " frames.";
        return shown;
    }
};

// The page fades in from the color over the second half of the transition and out to it over the first half, and the view with it, so it never stands at its full strength over a screen that is still dark.
TEST_F(NativeViewSceneTest, FadesInAndOutWithItsScene) {
    const float step = 2.0F / (kSeconds * 60.0F);
    const std::vector<Shown> opening = open(make(Kind::Fade));
    float last = 0.0F;
    int steps = 0;
    for (const Shown& shown : opening) {
        const float opacity = shown.visible ? shown.opacity : 0.0F;
        EXPECT_GE(opacity, last - 0.001F);
        EXPECT_LE(opacity, last + step * 1.5F);
        steps += opacity > 0.0F && opacity < 1.0F ? 1 : 0;
        last = opacity;
    }

    EXPECT_GE(steps, 10);
    frames(2);
    EXPECT_TRUE(getShown().visible);
    EXPECT_FLOAT_EQ(getShown().opacity, 1.0F);

    const std::vector<Shown> leaving = leave(make(Kind::Fade));
    last = 1.0F;
    for (const Shown& shown : leaving) {
        const float opacity = shown.visible ? shown.opacity : 0.0F;
        EXPECT_LE(opacity, last + 0.001F);
        EXPECT_GE(opacity, last - step * 1.5F);
        last = opacity;
    }

    EXPECT_FALSE(getShown().visible);
}

// The scenes push each other out to the left, so the view comes in from the right edge with its scene and leaves over the left one.
TEST_F(NativeViewSceneTest, MovesWithAScene) {
    const float width = getScreen().width;
    const std::vector<Shown> opening = open(make(Kind::Push));
    frames(2);
    const float rest = getShown().left;
    float last = rest + width;
    for (const Shown& shown : opening) {
        if (shown.visible) {
            EXPECT_LE(shown.left, last + 0.5F);
            EXPECT_GE(shown.left, rest - 0.5F);
            EXPECT_FLOAT_EQ(shown.opacity, 1.0F);
            last = shown.left;
        }
    }

    EXPECT_LT(last, rest + width * 0.1F);
    const std::vector<Shown> leaving = leave(make(Kind::Push));
    ASSERT_GT(leaving.size(), 10U);
    EXPECT_LT(leaving[8].left, rest - width * 0.1F);
}

// The menu wipes over the page from its right edge, and the view shows only left of that edge.
TEST_F(NativeViewSceneTest, ShowsOnlyThroughThePartOfItsScene) {
    static_cast<void>(open(make(Kind::Fade)));
    frames(2);
    const math::Rect2D screen = getScreen();
    float last = screen.getRight();
    for (const Shown& shown : leave(make(Kind::Wipe))) {
        if (shown.visible) {
            EXPECT_LE(shown.clip.getRight(), last + 0.5F);
            last = shown.clip.getRight();
        }
    }

    EXPECT_LT(last, screen.getRight() * 0.7F);
}

// An effect that draws a scene in pieces, turned or from behind says nothing of its place, so the view stays away until its scene stands alone.
TEST_F(NativeViewSceneTest, StaysHiddenThroughAnEffectThatItCannotFollow) {
    for (const Kind kind : {Kind::Dissolve, Kind::FlipX, Kind::PageTurn, Kind::Iris}) {
        SCOPED_TRACE(testing::Message() << "kind " << static_cast<int>(kind));
        for (const Shown& shown : open(make(kind))) {
            EXPECT_FALSE(shown.visible);
        }

        frames(2);
        EXPECT_TRUE(getShown().visible);
        for (const Shown& shown : leave(make(kind))) {
            EXPECT_FALSE(shown.visible);
        }

        frames(2);
    }
}

// The fade of a dialog is a motion of its nodes, so the view that it holds comes and goes with it, while no scene changes.
TEST_F(NativeViewSceneTest, FadesWithTheDialogThatHoldsIt) {
    std::vector<std::string> log;
    const auto screen = std::make_shared<test::RecordingScreen>(getUi(), "place", log, R"({"kind": "column", "children": [{"kind": "nativeView", "id": "map", "plugin": "maps", "view": "map", "width": 200, "height": 100}]})");
    const std::shared_ptr<Presentation> dialog = getUi().getNavigation().present(screen, {.style = std::string(Presentation::kDialog)});
    int partial = 0;
    float last = 0.0F;
    for (int frame = 0; frame < 30; ++frame) {
        frames();
        const Shown shown = getShown();
        const float opacity = shown.visible ? shown.opacity : 0.0F;
        EXPECT_GE(opacity, last - 0.001F);
        partial += opacity > 0.0F && opacity < 1.0F ? 1 : 0;
        last = opacity;
    }

    EXPECT_GE(partial, 5);
    EXPECT_FLOAT_EQ(last, 1.0F);
}

} // namespace haylen::ui
