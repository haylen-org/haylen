#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/Scaling.hpp"
#include "support/AllocationTracker.hpp"
#include "support/Failure.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

// The frame of an app: a bar of 80 units on top with a button, and the middle under it, split into a list and a detail, where the screens lay out, with a picture in the package that a screen shows, which arrives some frames after the screen first draws.
class NavigationTest : public ::testing::Test, public test::UiFixture {
  protected:
    NavigationTest() : UiFixture({{"content/icons/square.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#3366FF"/></svg>)"}}) {
        frame = mount(R"({"kind": "column", "gap": 0, "children": [{"kind": "row", "id": "bar", "height": 80, "children": [{"kind": "button", "id": "home", "text": "Home"}]}, {"kind": "row", "id": "middle", "grow": 1, "gap": 0, "align": "stretch", "children": [{"kind": "column", "id": "list", "grow": 1, "align": "stretch"}, {"kind": "column", "id": "detail", "grow": 1, "align": "stretch"}]}]})");
    }

    std::shared_ptr<test::RecordingScreen> make(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log);
    }

    std::shared_ptr<test::RecordingScreen> makePicture(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log, R"({"kind": "column", "children": [{"kind": "image", "id": "picture", "image": "icons/square.svg", "width": 64, "height": 64}]})");
    }

    // A screen of one column of 3000 units that scrolls, and how far it scrolled.
    std::shared_ptr<test::RecordingScreen> makeList(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log, R"({"kind": "scroll", "id": "list", "align": "stretch", "children": [{"kind": "column", "id": "rows", "gap": 0, "children": [{"kind": "spacer", "height": 3000}]}]})");
    }
    [[nodiscard]] float getScrolled(const Screen& screen) const {
        return getBounds(*screen.getGui(), "list").y - getBounds(*screen.getGui(), "rows").y;
    }

    // The middle of the display across and a share of its height down, in UI units.
    [[nodiscard]] math::Vec2 at(float share) {
        const math::Rect2D display = getUi().getBackend().getLiftedDisplayRect();
        return {display.getCenter().x, display.y + display.height * share};
    }

    [[nodiscard]] Navigation& getNavigation() {
        return getUi().getNavigation();
    }

    [[nodiscard]] Region getArea(const std::string& node) const {
        return {.gui = frame, .node = node};
    }

    [[nodiscard]] bool hasEntry(const std::string& entry) const {
        return std::ranges::find(log, entry) != log.end();
    }

    // Presses and lifts the back within one frame, more than once for a button that bounces.
    void pressBack(int presses = 1) {
        for (int press = 0; press < presses; ++press) {
            getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true});
            getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true});
        }

        frames(1);
    }

    // How often the back reached the root of a GUI, which it does once nothing goes back.
    [[nodiscard]] std::ptrdiff_t countCancels() const {
        return std::ranges::count_if(getEventNames(), [](const std::string& name) { return name.ends_with(":cancel"); });
    }

    // Runs the frames of a transition of the default duration and one more.
    void settle() {
        frames(30);
    }

    // Makes the window as narrow as a phone in portrait, with one UI unit for each point of the screen.
    void usePhone() {
        getFixture().device().resize({480.0F, 1000.0F});
        getUi().setScaling({.mode = Scaling::Mode::Physical, .factor = 1.0F});
        frames(3);
    }

    // Press and drag the pointer at points in UI units.
    void clickUi(math::Vec2 point) {
        click(point * getUi().getBackend().getScale());
    }
    void dragUi(math::Vec2 from, math::Vec2 to) {
        drag(from * getUi().getBackend().getScale(), to * getUi().getBackend().getScale(), 8);
    }

    void touchUi(platform::Event::Type type, math::Vec2 point) {
        touch(type, 1, point * getUi().getBackend().getScale());
    }

    // Moves a finger over some frames and lifts it, at once with the speed it moves at, or once it rested, both in UI units.
    void flick(math::Vec2 from, math::Vec2 to, int steps, int rest = 0) {
        using Type = platform::Event::Type;
        const float scale = getUi().getBackend().getScale();
        touch(Type::TouchBegan, 1, from * scale);
        frames(1);
        for (int step = 1; step <= steps; ++step) {
            touch(Type::TouchMoved, 1, (from + (to - from) * (static_cast<float>(step) / static_cast<float>(steps))) * scale);
            frames(1);
        }

        frames(rest);
        touch(Type::TouchEnded, 1, to * scale);
        frames(1);
    }

    std::shared_ptr<Gui> frame;
    std::vector<std::string> log;
};

TEST_F(NavigationTest, ShowsTheRootScreenInTheAreaOfItsStack) {
    const auto home = make("home");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    frames(2);

    EXPECT_EQ(home->getState(), Screen::State::Shown);
    EXPECT_FLOAT_EQ(getBounds(*home->getGui(), "open").x, getBounds(*frame, "list").x);
    EXPECT_FLOAT_EQ(getBounds(*home->getGui(), "open").y, getBounds(*frame, "list").y);
    EXPECT_EQ(log, (std::vector<std::string>{"home:build", "home:appear", "home:appeared"}));

    clearEvents();
    click(*home->getGui(), "open");
    EXPECT_EQ(findLastEvent("click").id, "open");
}

// The render stage of a view that does not show the current scenes draws no screen, so a screen draws its world once in each frame.
TEST_F(NavigationTest, RendersTheScreensOnlyInTheCurrentView) {
    const auto home = make("home");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    frames(2);
    const int rendered = home->renders;

    getUi().render(getEngine(), {.view = scenes::ViewsClient::View{.index = 0, .current = false, .effect = false, .next = nullptr}});
    EXPECT_EQ(home->renders, rendered);

    getUi().render(getEngine(), {.view = scenes::ViewsClient::View{.index = 0, .current = true, .effect = false, .next = nullptr}});
    EXPECT_EQ(home->renders, rendered + 1);
}

// The frame never moves or rebuilds while the screens slide inside the area of the stack, which cuts them at its edges.
TEST_F(NavigationTest, SlidesOnlyTheScreensOfTheStackWhileTheFrameStays) {
    const auto home = make("home");
    const auto profile = make("profile");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    frames(2);
    const math::Rect2D bar = getBounds(*frame, "home");
    const math::Rect2D list = getBounds(*frame, "list");

    stack->push(profile);
    frames(8);
    ASSERT_TRUE(stack->isTransitioning());
    EXPECT_EQ(getBounds(*frame, "home"), bar);
    EXPECT_GT(getBounds(*profile->getGui(), "open").x, list.x);
    EXPECT_LT(getBounds(*home->getGui(), "open").x, list.x);
    EXPECT_EQ(profile->getState(), Screen::State::Appearing);
    EXPECT_EQ(home->getState(), Screen::State::Disappearing);

    settle();
    EXPECT_FALSE(stack->isTransitioning());
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").x, list.x);
    EXPECT_EQ(home->getState(), Screen::State::Hidden);
    EXPECT_EQ(profile->getState(), Screen::State::Shown);
    EXPECT_TRUE(hasEntry("home:disappeared"));
    EXPECT_TRUE(hasEntry("profile:appeared"));
}

// The screens of a change take no input until it ends, while the frame keeps its input.
TEST_F(NavigationTest, TakesNoInputInTheScreensOfAChangeThatPlays) {
    const auto home = make("home");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    frames(2);
    stack->push(make("profile"));
    frames(4);
    ASSERT_TRUE(stack->isTransitioning());

    clearEvents();
    click(getBounds(*home->getGui(), "open").getCenter());
    EXPECT_TRUE(getEventNames().empty());
    click(*frame, "home");
    EXPECT_EQ(findLastEvent("click").id, "home");
}

// A popped screen leaves for good, while the screen under it shows again with the GUI it built once.
TEST_F(NavigationTest, PopsTheTopScreenAndShowsTheScreenUnderItAgain) {
    const auto home = make("home");
    const auto profile = make("profile");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    stack->push(profile);
    settle();
    const std::shared_ptr<Gui> profileGui = profile->getGui();

    stack->pop();
    settle();
    EXPECT_EQ(stack->size(), 1U);
    EXPECT_EQ(profile->getState(), Screen::State::Removed);
    EXPECT_FALSE(getUi().isMounted(*profileGui));
    EXPECT_TRUE(hasEntry("profile:remove"));
    EXPECT_EQ(home->getState(), Screen::State::Shown);
    EXPECT_EQ(home->builds, 1);
    EXPECT_EQ(profile->getStack(), nullptr);
}

// A deep link sets the whole stack at once, and the screens under the top build their GUIs only when they show.
TEST_F(NavigationTest, BuildsOnlyTheTopScreenOfADeepLink) {
    const auto home = make("home");
    const auto artist = make("artist");
    const auto album = make("album");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list")});
    stack->replaceAll({home, artist, album}, NavigationTransition::instant());
    frames(2);

    EXPECT_EQ(album->getState(), Screen::State::Shown);
    EXPECT_EQ(home->builds, 0);
    EXPECT_EQ(artist->builds, 0);

    stack->pop();
    settle();
    EXPECT_EQ(artist->builds, 1);
    EXPECT_EQ(artist->getState(), Screen::State::Shown);
}

// A screen moves in only once its GUI laid out with every picture it shows, so no picture pops in while it slides.
TEST_F(NavigationTest, HoldsATransitionUntilThePicturesOfTheScreenThatComesArrived) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    frames(2);
    const math::Rect2D list = getBounds(*frame, "list");
    const auto gallery = makePicture("gallery");
    stack->push(gallery);
    frames(2);
    ASSERT_TRUE(stack->isTransitioning());
    EXPECT_FLOAT_EQ(getBounds(*gallery->getGui(), "picture").x, list.x + list.width);

    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gallery->getGui(), "picture").x < list.x + list.width; }));
    EXPECT_TRUE(getUi().getContext().getImage("icons/square.svg", {64.0F, 64.0F}).isValid());
    settle();
    EXPECT_FALSE(stack->isTransitioning());
}

// The frame that builds a heavy screen takes long, and the change that follows it still moves the screens from their start.
TEST_F(NavigationTest, MovesFromTheStartAfterAFrameThatTookLong) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    frames(2);
    const math::Rect2D list = getBounds(*frame, "list");
    const float bottom = getUi().getBackend().getLiftedDisplayRect().getBottom();
    const auto profile = make("profile");
    stack->push(profile);
    frames(1);
    getFixture().frames(1, 0.1);
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").x, list.x + list.width);
    frames(1);
    EXPECT_LT(getBounds(*profile->getGui(), "open").x, list.x + list.width);
    settle();

    const auto cover = make("cover");
    const std::shared_ptr<Presentation> shown = getNavigation().present(cover, {.style = std::string(Presentation::kFullScreen)});
    frames(1);
    getFixture().frames(1, 0.1);
    EXPECT_GE(getBounds(*cover->getGui(), "open").y, bottom);
    settle();

    const float rest = getBounds(*cover->getGui(), "open").y;
    shown->dismiss();
    getFixture().frames(1, 0.1);
    EXPECT_FLOAT_EQ(getBounds(*cover->getGui(), "open").y, rest);
    frames(1);
    EXPECT_GT(getBounds(*cover->getGui(), "open").y, rest);
    settle();
    EXPECT_TRUE(shown->isDismissed());
}

// A presentation rises only once its screen laid out with every picture it shows.
TEST_F(NavigationTest, HoldsAPresentationUntilThePicturesOfItsScreenArrived) {
    frames(2);
    const auto sheet = makePicture("sheet");
    const std::shared_ptr<Presentation> shown = getNavigation().present(sheet, {.style = std::string(Presentation::kFullScreen)});
    frames(2);
    const float bottom = getUi().getBackend().getLiftedDisplayRect().getBottom();
    EXPECT_GE(getBounds(*sheet->getGui(), "picture").y, bottom);

    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*sheet->getGui(), "picture").y < bottom; }));
    EXPECT_TRUE(getUi().getContext().getImage("icons/square.svg", {64.0F, 64.0F}).isValid());
    settle();
    EXPECT_FALSE(shown->isDismissed());
    EXPECT_EQ(sheet->getState(), Screen::State::Shown);
}

// A screen whose GUI never lays out, such as one whose area does not draw, still moves in once the change waited as long as it waits.
TEST_F(NavigationTest, StartsATransitionThatWaitedAsLongAsItWaits) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    frames(2);
    frame->set("list", core::Json::parse(R"({"visible": false})"));
    frames(2);
    stack->push(make("profile"));
    frames(static_cast<int>(Navigation::kReadyWait * 60.0F) - 6);
    ASSERT_TRUE(stack->isTransitioning());
    EXPECT_FALSE(hasEntry("profile:appeared"));

    settle();
    settle();
    EXPECT_FALSE(stack->isTransitioning());
    EXPECT_TRUE(hasEntry("profile:appeared"));
}

TEST_F(NavigationTest, RefusesAScreenThatAnotherStackHolds) {
    const auto home = make("home");
    const std::shared_ptr<NavigationStack> first = getNavigation().createStack({.region = getArea("list"), .root = home});
    const std::shared_ptr<NavigationStack> second = getNavigation().createStack({.region = getArea("detail")});
    EXPECT_EQ(test::Failure::describe([&] { second->push(home); }), "The screen already shows in another navigation stack or in a presentation.");
    EXPECT_EQ(test::Failure::describe([&] { first->push(home); }), "A navigation stack holds each screen once.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createStack({.region = {.gui = frame, .node = "sidebar"}})); }), "The GUI of the region has no node with the id \"sidebar\".");
}

// Each tab keeps its stack with the GUIs of its screens, and selecting the tab that shows goes back to its root.
TEST_F(NavigationTest, KeepsTheStackOfEveryTab) {
    const auto home = make("home");
    const auto search = make("search");
    const auto album = make("album");
    // clang-format off
    const std::shared_ptr<NavigationTabs> tabs = getNavigation().createTabs({.region = getArea("list"), .tabs = {
        {.id = "home", .root = [home] { return home; }},
        {.id = "search", .root = [search] { return search; }},
    }, .selected = "home"});
    // clang-format on
    tabs->getCurrent()->push(album);
    settle();
    EXPECT_EQ(search->builds, 0);

    tabs->select("search");
    frames(2);
    EXPECT_EQ(album->getState(), Screen::State::Hidden);
    EXPECT_EQ(search->getState(), Screen::State::Shown);
    EXPECT_EQ(tabs->getStack("home")->size(), 2U);

    tabs->select("home");
    frames(2);
    EXPECT_EQ(album->getState(), Screen::State::Shown);
    EXPECT_EQ(album->builds, 1);
    EXPECT_EQ(search->getState(), Screen::State::Hidden);

    tabs->select("home");
    settle();
    EXPECT_EQ(tabs->getStack("home")->size(), 1U);
    EXPECT_THROW(tabs->select("library"), std::invalid_argument);
}

// A tab whose root fails stays unselected, and the tab that showed keeps showing.
TEST_F(NavigationTest, KeepsTheTabThatShowsWhenTheRootOfAnotherFails) {
    const auto home = make("home");
    // clang-format off
    const std::shared_ptr<NavigationTabs> tabs = getNavigation().createTabs({.region = getArea("list"), .tabs = {
        {.id = "home", .root = [home] { return home; }},
        {.id = "search", .root = [] { return std::shared_ptr<Screen>(); }},
    }, .selected = "home"});
    // clang-format on
    settle();

    EXPECT_THROW(tabs->select("search"), std::invalid_argument);
    EXPECT_EQ(tabs->getSelected(), "home");
    EXPECT_EQ(home->getState(), Screen::State::Shown);
    EXPECT_EQ(tabs->findStack("search"), nullptr);

    tabs->select("home");
    frames(2);
    EXPECT_EQ(home->getState(), Screen::State::Shown);
}

// A split whose placeholder fails closes the stacks it opened, so its root leaves.
TEST_F(NavigationTest, ClosesTheStacksOfASplitWhosePlaceholderFails) {
    const auto inbox = make("inbox");
    EXPECT_THROW(static_cast<void>(getNavigation().createSplit({.primary = getArea("list"), .detail = getArea("detail"), .root = inbox, .placeholder = [] { return std::shared_ptr<Screen>(); }})), std::invalid_argument);
    EXPECT_EQ(inbox->getState(), Screen::State::Removed);
}

// Collapsed, the detail goes on top of the list as one stack, and it moves back to the detail area with its GUI once the split expands.
TEST_F(NavigationTest, MovesTheDetailOntoTheListWhenTheSplitCollapses) {
    const auto inbox = make("inbox");
    const auto chat = make("chat");
    const auto empty = make("empty");
    const std::shared_ptr<NavigationSplit> split = getNavigation().createSplit({.primary = getArea("list"), .detail = getArea("detail"), .root = inbox, .placeholder = [empty] { return empty; }});
    frames(2);
    EXPECT_EQ(empty->getState(), Screen::State::Shown);

    split->showDetail(chat);
    frames(2);
    EXPECT_EQ(empty->getState(), Screen::State::Removed);
    EXPECT_FLOAT_EQ(getBounds(*chat->getGui(), "open").x, getBounds(*frame, "detail").x);
    EXPECT_EQ(inbox->getState(), Screen::State::Shown);

    split->setCollapsed(true);
    frames(2);
    EXPECT_EQ(split->getPrimary()->getTop(), chat);
    EXPECT_EQ(inbox->getState(), Screen::State::Hidden);
    EXPECT_FLOAT_EQ(getBounds(*chat->getGui(), "open").x, getBounds(*frame, "list").x);
    EXPECT_TRUE(split->hasDetail());

    split->setCollapsed(false);
    frames(2);
    EXPECT_EQ(split->getDetail()->getTop(), chat);
    EXPECT_EQ(chat->builds, 1);
    EXPECT_EQ(inbox->getState(), Screen::State::Shown);

    split->setCollapsed(true);
    split->clearDetail();
    settle();
    EXPECT_FALSE(split->hasDetail());
    EXPECT_EQ(chat->getState(), Screen::State::Removed);
    EXPECT_EQ(inbox->getState(), Screen::State::Shown);
}

// A presentation draws above everything, and the GUIs under it take no input until it leaves.
TEST_F(NavigationTest, PresentsAScreenThatTakesTheInputOfTheGuisUnderIt) {
    const auto compose = make("compose");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(compose, {.style = std::string(Presentation::kFullScreen)});
    settle();
    ASSERT_EQ(compose->getState(), Screen::State::Shown);

    clearEvents();
    click(getBounds(*frame, "home").getCenter());
    EXPECT_EQ(findLastEvent("click").id, "open");
    clearEvents();
    click(*compose->getGui(), "open");
    EXPECT_EQ(findLastEvent("click").id, "open");

    sheet->dismiss();
    settle();
    EXPECT_EQ(compose->getState(), Screen::State::Removed);
    EXPECT_TRUE(getNavigation().getPresentations().empty());
    clearEvents();
    click(*frame, "home");
    EXPECT_EQ(findLastEvent("click").id, "home");
}

// The system back goes through the layers from the top: in each presentation it pops the innermost stack, then dismisses a modal presentation or lowers a sheet that is not modal to its lowest detent, and in the app it pops the innermost stack and then goes to the first tab, and only once every layer gave way do the listeners of the question hear it.
TEST_F(NavigationTest, GoesBackThroughEveryLayerFromTheTop) {
    usePhone();
    int heard = 0;
    const core::ScopedConnection listening(getEngine().getEvents().on<core::Engine::BackRequested>([&heard](const core::Engine::BackRequested&, core::EventBus::Event&) { ++heard; }));
    const auto home = make("home");
    const auto search = make("search");
    // clang-format off
    const std::shared_ptr<NavigationTabs> tabs = getNavigation().createTabs({.region = getArea("list"), .tabs = {
        {.id = "home", .root = [home] { return home; }},
        {.id = "search", .root = [search] { return search; }},
    }, .selected = "search"});
    // clang-format on
    tabs->getCurrent()->push(make("artist"));

    const std::string hosting = R"({"kind": "column", "children": [{"kind": "column", "id": "inner", "grow": 1}]})";
    const auto queue = std::make_shared<test::RecordingScreen>(getUi(), "queue", log, hosting);
    const std::shared_ptr<Presentation> beside = getNavigation().present(queue, {.modal = false, .detents = {{.kind = Presentation::Detent::Kind::Height, .height = 200.0F}, {.kind = Presentation::Detent::Kind::Large}}, .detent = 1});
    settle();
    const std::shared_ptr<NavigationStack> queueStack = getNavigation().createStack({.region = {.gui = queue->getGui(), .node = "inner"}, .root = make("tracks")});
    queueStack->push(make("track"));

    const auto compose = std::make_shared<test::RecordingScreen>(getUi(), "compose", log, hosting);
    const std::shared_ptr<Presentation> sheet = getNavigation().present(compose, {});
    settle();
    const std::shared_ptr<NavigationStack> composeStack = getNavigation().createStack({.region = {.gui = compose->getGui(), .node = "inner"}, .root = make("draft")});
    composeStack->push(make("recipients"));
    settle();
    EXPECT_TRUE(getEngine().isBackCaptured());
    EXPECT_EQ(heard, 0);

    key(input::Key::Escape);
    settle();
    EXPECT_EQ(composeStack->size(), 1U);
    EXPECT_FALSE(sheet->isDismissed());

    key(input::Key::Escape);
    settle();
    EXPECT_TRUE(sheet->isDismissed());
    EXPECT_EQ(queueStack->size(), 2U);

    key(input::Key::Escape);
    settle();
    EXPECT_EQ(queueStack->size(), 1U);
    EXPECT_EQ(beside->getDetent(), 1U);

    key(input::Key::Escape);
    settle();
    EXPECT_EQ(beside->getDetent(), 0U);
    EXPECT_EQ(tabs->getCurrent()->size(), 2U);

    key(input::Key::Escape);
    settle();
    EXPECT_EQ(tabs->getCurrent()->size(), 1U);
    EXPECT_EQ(tabs->getSelected(), "search");

    key(input::Key::Escape);
    settle();
    EXPECT_EQ(tabs->getSelected(), "home");
    EXPECT_FALSE(getEngine().isBackCaptured());
    EXPECT_EQ(heard, 1);
    EXPECT_FALSE(beside->isDismissed());
}

// A button that bounces presses again before the person saw the screen that the first press brought, in the same frame or in the next ones, and takes no other screen away and never leaves the app.
TEST_F(NavigationTest, APressBeforeTheScreenOfTheLastBackShowedChangesNothing) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("middle"), .root = make("home")});
    for (const char* name : {"list", "detail", "photo"}) {
        stack->push(make(name));
        settle();
    }

    for (const std::size_t left : {3U, 2U, 1U}) {
        pressBack(2);
        pressBack();
        EXPECT_EQ(stack->size(), left);
        frames(1);
        pressBack();
        EXPECT_EQ(stack->size(), left);
        EXPECT_TRUE(getEngine().isBackCaptured());

        // The person presses again on purpose while the transition of the first press still plays.
        frames(7);
        EXPECT_TRUE(stack->isTransitioning());
    }

    EXPECT_FALSE(getEngine().isBackCaptured());
    EXPECT_EQ(countCancels(), 0);
}

// The first press pops the screen of a tab, and the second one, which comes before the root of the tab shows, never leaves the tab.
TEST_F(NavigationTest, APressBeforeTheRootOfATabShowedKeepsTheTab) {
    const std::shared_ptr<NavigationTabs> tabs = getNavigation().createTabs({.region = getArea("middle"), .tabs = {{.id = "home", .root = [this] { return make("home"); }}, {.id = "search", .root = [this] { return make("search"); }}}, .selected = "search"});
    tabs->getCurrent()->push(make("found"), NavigationTransition::instant());
    settle();

    pressBack(2);
    pressBack();
    EXPECT_EQ(tabs->getSelected(), "search");
    EXPECT_EQ(tabs->getCurrent()->size(), 1U);
    settle();
    pressBack();
    EXPECT_EQ(tabs->getSelected(), "home");
}

// A game goes back nowhere, so it hears every press of the button that it shares with the back.
TEST_F(NavigationTest, AnAppThatGoesBackNowhereHearsEveryPress) {
    int presses = 0;
    core::LifetimeSource owner;
    // clang-format off
    getEngine().getService<input::Input>().on([&presses](const platform::Event& event) {
        presses += event.type == platform::Event::Type::KeyDown && event.key == input::Key::Escape ? 1 : 0;
    }, owner.getLifetime());
    // clang-format on
    clearEvents();
    for (int press = 0; press < 3; ++press) {
        pressBack();
    }

    frames(1);
    EXPECT_EQ(presses, 3);
    EXPECT_EQ(countCancels(), 3);
}

// A finger from the edge takes the top screen with it and goes back past half of the way, and every hook has its pair.
TEST_F(NavigationTest, GoesBackUnderAFingerFromTheEdge) {
    usePhone();
    const auto home = make("home");
    const auto profile = make("profile");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    stack->setEdgeBack(true);
    stack->push(profile);
    settle();
    const math::Rect2D list = getBounds(*frame, "list");
    const float y = list.getCenter().y;
    log.clear();
    touchUi(platform::Event::Type::TouchBegan, {list.x + 5.0F, y});
    frames(1);
    for (int step = 1; step <= 10; ++step) {
        touchUi(platform::Event::Type::TouchMoved, {list.x + 5.0F + list.width * 0.07F * static_cast<float>(step), y});
        frames(1);
    }

    frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{"profile:back", "profile:disappear", "home:appear"}));
    EXPECT_EQ(stack->size(), 2U);
    EXPECT_NEAR(getBounds(*profile->getGui(), "open").x, list.x + list.width * 0.7F - getUi().getBackend().getScrollArbiter().getDragSlop(), 1.0F);

    frames(20);
    touchUi(platform::Event::Type::TouchEnded, {list.x + 5.0F + list.width * 0.7F, y});
    settle();
    EXPECT_EQ(stack->getTop(), home);
    EXPECT_EQ(log, (std::vector<std::string>{"profile:back", "profile:disappear", "home:appear", "profile:disappeared", "home:appeared", "profile:remove"}));
    EXPECT_EQ(home->getState(), Screen::State::Shown);
}

TEST_F(NavigationTest, ReturnsAScreenThatAFingerLetsGoNearTheEdge) {
    usePhone();
    const auto home = make("home");
    const auto profile = make("profile");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    stack->setEdgeBack(true);
    stack->push(profile);
    settle();
    const math::Rect2D list = getBounds(*frame, "list");
    log.clear();
    flick({list.x + 5.0F, list.getCenter().y}, {list.x + 5.0F + list.width * 0.4F, list.getCenter().y}, 10, 20);
    settle();
    EXPECT_EQ(log, (std::vector<std::string>{"profile:back", "profile:disappear", "home:appear", "home:disappear", "profile:appear", "home:disappeared", "profile:appeared"}));
    EXPECT_EQ(stack->getTop(), profile);
    EXPECT_EQ(profile->getState(), Screen::State::Shown);
    EXPECT_EQ(home->getState(), Screen::State::Hidden);
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").x, list.x);

    // A screen with unsaved work stays where it is and hears nothing but the question.
    profile->keeping = true;
    log.clear();
    flick({list.x + 5.0F, list.getCenter().y}, {list.x + 5.0F + list.width * 0.9F, list.getCenter().y}, 10);
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").x, list.x);
    settle();
    EXPECT_EQ(log, std::vector<std::string>{"profile:back"});

    // Another change of the stack ends the drag at once.
    profile->keeping = false;
    touchUi(platform::Event::Type::TouchBegan, {list.x + 5.0F, list.getCenter().y});
    frames(1);
    touchUi(platform::Event::Type::TouchMoved, {list.x + 100.0F, list.getCenter().y});
    frames(3);
    ASSERT_TRUE(stack->isTransitioning());
    stack->push(make("settings"), NavigationTransition::instant());
    EXPECT_EQ(profile->getState(), Screen::State::Hidden);
    EXPECT_EQ(home->getState(), Screen::State::Hidden);
    EXPECT_EQ(stack->size(), 3U);
}

// The edge takes only a drag into the area: a tap presses what lies under it, a drag along the edge scrolls, a drag over a play area belongs to the game, and a stack goes back this way only where the system does unless the app says so.
TEST_F(NavigationTest, LeavesEverythingElseAtTheEdgeAlone) {
    usePhone();
    const auto rows = makeList("rows");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    stack->push(rows);
    settle();
    const math::Rect2D list = getBounds(*frame, "list");
    const math::Vec2 edge{list.x + 5.0F, list.getCenter().y};
    const math::Vec2 inside{list.x + list.width * 0.9F, edge.y};
    flick(edge, inside, 10);
    settle();
    EXPECT_EQ(stack->size(), 2U);

    getNavigation().setEdgeBack(true);
    flick(edge, edge - math::Vec2{0.0F, 200.0F}, 10, 20);
    settle();
    EXPECT_EQ(stack->size(), 2U);
    EXPECT_GT(getScrolled(*rows), 100.0F);

    stack->push(make("form"));
    settle();
    clearEvents();
    const math::Vec2 button{edge.x, getBounds(*stack->getTop()->getGui(), "open").getCenter().y};
    flick(button, button, 1);
    frames(1);
    EXPECT_EQ(findLastEvent("click").id, "open");

    stack->push(std::make_shared<test::RecordingScreen>(getUi(), "game", log, R"({"kind": "playArea", "id": "play", "align": "stretch", "height": 900})"));
    settle();
    getNavigation().setEdgeBack(std::nullopt);
    getFixture().device().setEdgeBack(true);
    frames(1);
    flick(edge, inside, 10);
    settle();
    EXPECT_EQ(stack->size(), 4U);
    stack->setEdgeBack(true);
    frames(1);
    flick(edge, inside, 4);
    settle();
    EXPECT_EQ(stack->size(), 3U);
}

TEST_F(NavigationTest, KeepsAScreenWhoseBackHookTakesTheBack) {
    const auto draft = make("draft");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    stack->push(draft);
    settle();
    draft->keeping = true;

    EXPECT_TRUE(getNavigation().goBack());
    settle();
    EXPECT_EQ(stack->getTop(), draft);
    EXPECT_TRUE(hasEntry("draft:back"));

    draft->keeping = false;
    EXPECT_TRUE(getNavigation().goBack());
    settle();
    EXPECT_EQ(stack->size(), 1U);
}

// A handler of a change that changes the stack again finishes the first change, so the screens it removed leave and the screen it covered hides.
TEST_F(NavigationTest, FinishesAChangeWhoseHandlerChangesTheStack) {
    const auto home = make("home");
    const auto artist = make("artist");
    const auto album = make("album");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    stack->push(artist);
    settle();

    bool pushed = false;
    // clang-format off
    const core::Connection pushAlbum = stack->changed.connect([&](NavigationStack& changed) {
        if (!std::exchange(pushed, true)) {
            changed.push(album);
        }
    });
    // clang-format on
    stack->replaceAll({make("search")});
    settle();

    EXPECT_EQ(stack->getTop(), album);
    EXPECT_EQ(album->getState(), Screen::State::Shown);
    EXPECT_EQ(home->getState(), Screen::State::Removed);
    EXPECT_EQ(artist->getState(), Screen::State::Removed);
    EXPECT_TRUE(hasEntry("artist:disappeared"));
}

// A stack in the GUI of a screen shows and hides with that screen, and closes once that screen leaves.
TEST_F(NavigationTest, ShowsAStackInAScreenWithThatScreen) {
    const std::string hosting = R"({"kind": "column", "children": [{"kind": "column", "id": "inner", "grow": 1}]})";
    const auto messages = std::make_shared<test::RecordingScreen>(getUi(), "messages", log, hosting);
    const std::shared_ptr<NavigationStack> outer = getNavigation().createStack({.region = getArea("list"), .root = messages});
    frames(2);
    const auto chat = make("chat");
    const std::shared_ptr<NavigationStack> inner = getNavigation().createStack({.region = {.gui = messages->getGui(), .node = "inner"}, .root = chat});
    frames(2);
    EXPECT_EQ(chat->getState(), Screen::State::Shown);

    outer->push(make("profile"));
    settle();
    EXPECT_EQ(chat->getState(), Screen::State::Hidden);

    outer->pop();
    settle();
    EXPECT_EQ(chat->getState(), Screen::State::Shown);

    outer->replace(make("settings"));
    settle();
    EXPECT_TRUE(inner->isClosed());
    EXPECT_EQ(chat->getState(), Screen::State::Removed);
}

TEST_F(NavigationTest, ClosesTheStacksOfAGuiThatUnmounts) {
    const auto home = make("home");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = home});
    frames(2);
    getUi().unmount(*frame);
    EXPECT_TRUE(stack->isClosed());
    EXPECT_EQ(home->getState(), Screen::State::Removed);
}

// A sheet on a compact screen rests at its detent, moves to another one when the person drags its grabber, and leaves when dragged below its lowest one, once its screen agreed.
TEST_F(NavigationTest, DragsASheetBetweenItsDetentsAndAwayBelowTheLowest) {
    usePhone();
    const auto queue = make("queue");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(queue, {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    const math::Rect2D display = getUi().getBackend().getLiftedDisplayRect();
    const math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    const float medium = display.getBottom() - display.height * 0.5F;
    const float large = safe.y + Presentation::kSheetTop;
    EXPECT_NEAR(getBounds(*queue->getGui(), "open").y, medium + Presentation::kGrabberBand, 1.0F);

    const math::Vec2 grabber{display.getCenter().x, medium + Presentation::kGrabberBand * 0.5F};
    dragUi(grabber, {grabber.x, safe.y + 40.0F});
    settle();
    EXPECT_EQ(sheet->getDetent(), 1U);
    EXPECT_NEAR(getBounds(*queue->getGui(), "open").y, large + Presentation::kGrabberBand, 1.0F);

    // A tap on the grabber goes to the next detent, and from the highest one back to the lowest.
    clickUi({grabber.x, large + Presentation::kGrabberBand * 0.5F});
    settle();
    EXPECT_EQ(sheet->getDetent(), 0U);

    dragUi(grabber, {grabber.x, display.getBottom() - 4.0F});
    settle();
    EXPECT_TRUE(hasEntry("queue:back"));
    EXPECT_TRUE(sheet->isDismissed());
    EXPECT_EQ(queue->getState(), Screen::State::Removed);
}

// The speed that settles a sheet is the one of the finger that lets go of it, whatever a drag before it did.
TEST_F(NavigationTest, SettlesASheetWithTheSpeedOfTheLastDragAlone) {
    usePhone();
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("queue"), {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    const math::Rect2D display = getUi().getBackend().getLiftedDisplayRect();
    const float x = display.getCenter().x;
    const float medium = display.getBottom() - display.height * 0.5F + Presentation::kGrabberBand * 0.5F;
    const float large = getUi().getBackend().getLiftedSafeRect().y + Presentation::kSheetTop + Presentation::kGrabberBand * 0.5F;
    flick({x, medium}, {x, medium - 300.0F}, 5);
    settle();
    ASSERT_EQ(sheet->getDetent(), 1U);

    flick({x, large}, {x, large + 120.0F}, 5);
    settle();
    EXPECT_EQ(sheet->getDetent(), 0U);
}

// A flick of a thousand points a second down closes a sheet that it barely moved, as the sheets of the system close.
TEST_F(NavigationTest, FlicksASheetAwayByItsSpeedInPoints) {
    usePhone();
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("queue"), {.grabber = true});
    settle();
    const float x = getUi().getBackend().getLiftedDisplayRect().getCenter().x;
    const float top = getUi().getBackend().getLiftedSafeRect().y + Presentation::kSheetTop + Presentation::kGrabberBand * 0.5F;
    flick({x, top}, {x, top + 88.0F}, 4);
    settle();
    EXPECT_TRUE(sheet->isDismissed());
}

TEST_F(NavigationTest, GlidesASheetTheSameAtEveryFrameRate) {
    usePhone();
    const auto queue = make("queue");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(queue, {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    const float rest = getBounds(*queue->getGui(), "open").y;
    sheet->setDetent(1);
    getFixture().frames(3, 1.0 / 30.0);
    const float slow = getBounds(*queue->getGui(), "open").y;
    EXPECT_LT(slow, rest);
    settle();
    sheet->setDetent(0);
    settle();
    ASSERT_FLOAT_EQ(getBounds(*queue->getGui(), "open").y, rest);

    sheet->setDetent(1);
    getFixture().frames(12, 1.0 / 120.0);
    EXPECT_NEAR(getBounds(*queue->getGui(), "open").y, slow, 0.5F);
}

// The content of a sheet passes the finger on: a finger that moves up raises the sheet and then scrolls, and one that moves down scrolls the content to its start and then lowers the sheet.
TEST_F(NavigationTest, DragsASheetThroughItsContent) {
    usePhone();
    const auto queue = makeList("queue");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(queue, {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    flick(at(0.8F), at(0.5F), 10, 20);
    settle();
    EXPECT_EQ(sheet->getDetent(), 1U);
    EXPECT_NEAR(getScrolled(*queue), 0.0F, 0.01F);

    flick(at(0.8F), at(0.6F), 10, 20);
    settle();
    EXPECT_EQ(sheet->getDetent(), 1U);
    const float scrolled = getScrolled(*queue);
    EXPECT_GT(scrolled, 150.0F);

    flick(at(0.3F), at(0.4F), 10, 20);
    settle();
    EXPECT_EQ(sheet->getDetent(), 1U);
    EXPECT_LT(getScrolled(*queue), scrolled);
    EXPECT_GT(getScrolled(*queue), 0.0F);

    flick(at(0.3F), at(0.8F), 10, 20);
    settle();
    EXPECT_EQ(sheet->getDetent(), 0U);
    EXPECT_NEAR(getScrolled(*queue), 0.0F, 0.01F);
    EXPECT_FALSE(sheet->isDismissed());

    flick(at(0.6F), at(0.7F), 4);
    settle();
    EXPECT_TRUE(sheet->isDismissed());
}

// A fling belongs to the content while it has a way to go toward its start, so it never closes the sheet, and an app keeps the finger for the content alone.
TEST_F(NavigationTest, KeepsTheFlingOfTheContentOfASheet) {
    usePhone();
    const auto queue = makeList("queue");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(queue, {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    queue->getGui()->command(getUi().getContext(), "list", "scrollTo", core::Json{{"offset", 1000.0F}, {"animated", false}});
    frames(2);
    ASSERT_NEAR(getScrolled(*queue), 1000.0F, 0.5F);
    flick(at(0.6F), at(0.7F), 4);
    settle();
    EXPECT_FALSE(sheet->isDismissed());
    EXPECT_EQ(sheet->getDetent(), 0U);
    EXPECT_LT(getScrolled(*queue), 850.0F);
    sheet->dismiss();
    settle();

    const auto notes = makeList("notes");
    const std::shared_ptr<Presentation> still = getNavigation().present(notes, {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}, .contentDrags = false});
    settle();
    flick(at(0.8F), at(0.5F), 10, 20);
    settle();
    EXPECT_EQ(still->getDetent(), 0U);
    EXPECT_GT(getScrolled(*notes), 250.0F);
}

// A tap on the backdrop dismisses a sheet, while a finger that lands on the backdrop and travels, such as one that tries to scroll what lies under it, dismisses nothing.
TEST_F(NavigationTest, DismissesASheetWithATapOnItsBackdropAlone) {
    usePhone();
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("queue"), {});
    settle();
    const float scale = getUi().getBackend().getScale();
    const math::Vec2 backdrop{getUi().getBackend().getLiftedDisplayRect().getCenter().x * scale, 8.0F * scale};
    touch(platform::Event::Type::TouchBegan, 1, backdrop);
    for (int step = 1; step <= 6; ++step) {
        frames(1);
        touch(platform::Event::Type::TouchMoved, 1, backdrop + math::Vec2{0.0F, 30.0F * scale * static_cast<float>(step)});
    }

    touch(platform::Event::Type::TouchEnded, 1, backdrop + math::Vec2{0.0F, 180.0F * scale});
    settle();
    EXPECT_FALSE(sheet->isDismissed());

    touch(platform::Event::Type::TouchBegan, 1, backdrop);
    frames(2);
    EXPECT_FALSE(sheet->isDismissed());
    touch(platform::Event::Type::TouchEnded, 1, backdrop);
    settle();
    EXPECT_TRUE(sheet->isDismissed());
}

// A screen that keeps its place, such as one with unsaved work, refuses every dismissal by the person, and its sheet glides back to its detent.
TEST_F(NavigationTest, SpringsBackASheetWhoseScreenKeepsItsPlace) {
    usePhone();
    const auto draft = make("draft");
    draft->keeping = true;
    const std::shared_ptr<Presentation> sheet = getNavigation().present(draft, {.grabber = true});
    settle();
    const math::Rect2D display = getUi().getBackend().getLiftedDisplayRect();
    const float rest = getBounds(*draft->getGui(), "open").y;
    const math::Vec2 grabber{display.getCenter().x, rest - Presentation::kGrabberBand * 0.5F};

    dragUi(grabber, {grabber.x, display.getBottom() - 4.0F});
    settle();
    EXPECT_FALSE(sheet->isDismissed());
    EXPECT_NEAR(getBounds(*draft->getGui(), "open").y, rest, 1.0F);

    clickUi({display.getCenter().x, display.y + 4.0F});
    key(input::Key::Escape);
    settle();
    EXPECT_FALSE(sheet->isDismissed());
    EXPECT_EQ(std::ranges::count(log, std::string("draft:back")), 3);
}

// A presented flow hands its result to whoever presented it, and a dismissal by the person leaves no result.
TEST_F(NavigationTest, ReturnsTheResultOfAPresentedFlow) {
    const std::shared_ptr<Presentation> picker = getNavigation().present(make("picker"), {});
    core::Json heard;
    static_cast<void>(picker->dismissed.connect([&heard](Presentation& left) { heard = left.getResult(); }));
    settle();
    picker->dismiss(core::Json{{"color", "teal"}});
    settle();
    EXPECT_EQ(heard, (core::Json{{"color", "teal"}}));
    EXPECT_EQ(picker->getReason(), Presentation::Reason::Dismissed);

    const std::shared_ptr<Presentation> other = getNavigation().present(make("other"), {});
    settle();
    key(input::Key::Escape);
    settle();
    EXPECT_TRUE(other->isDismissed());
    EXPECT_TRUE(other->getResult().is_null());
    EXPECT_EQ(other->getReason(), Presentation::Reason::Person);
}

// An alert leaves with the action the person chose, the back chooses its cancel action, and an alert without one stays until one of its actions closes it.
TEST_F(NavigationTest, PresentsAlertsWhoseChosenActionIsTheResult) {
    const Navigation::Alert discard{.title = "Discard the draft?", .actions = {{.id = "keep", .text = "Keep", .role = Navigation::Alert::Role::Cancel}, {.id = "discard", .text = "Discard", .role = Navigation::Alert::Role::Destructive}}};
    // The focus starts on the cancel action, and the person moves to the destructive one beside it.
    const std::shared_ptr<Presentation> chosen = getNavigation().presentAlert(discard);
    settle();
    key(input::Key::Right);
    key(input::Key::Right);
    key(input::Key::Enter);
    settle();
    EXPECT_EQ(chosen->getResult(), "discard");
    EXPECT_EQ(chosen->getReason(), Presentation::Reason::Person);

    const std::shared_ptr<Presentation> cancelled = getNavigation().presentAlert(discard);
    settle();
    key(input::Key::Escape);
    settle();
    EXPECT_EQ(cancelled->getResult(), "keep");

    const std::shared_ptr<Presentation> required = getNavigation().presentAlert({.title = "Update required", .actions = {{.id = "update", .text = "Update"}}});
    settle();
    key(input::Key::Escape);
    settle();
    EXPECT_FALSE(required->isDismissed());
    key(input::Key::Enter);
    settle();
    EXPECT_EQ(required->getResult(), "update");

    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().presentAlert({.title = "Empty"})); }), "An alert needs at least one action.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().presentAlert({.actions = {{.id = "a", .text = "A"}, {.id = "a", .text = "A"}}})); }), "The alert uses the action id \"a\" more than once.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().presentAlert({.actions = {{.id = "a", .text = "A", .role = Navigation::Alert::Role::Cancel}, {.id = "b", .text = "B", .role = Navigation::Alert::Role::Cancel}}})); }), "An alert has one cancel action at most.");
}

// An action sheet points at its control from under it on a wide screen, rises from the bottom of a compact one, and a tap outside it chooses its cancel action.
TEST_F(NavigationTest, ShowsAnActionSheetNextToItsAnchorOrFromTheBottom) {
    const Navigation::Alert sharing{.style = Navigation::Alert::Style::ActionSheet, .title = "Share", .actions = {{.id = "copy", .text = "Copy link"}, {.id = "cancel", .text = "Cancel", .role = Navigation::Alert::Role::Cancel}}, .anchor = getArea("home")};
    const std::shared_ptr<Presentation> wide = getNavigation().presentAlert(sharing);
    settle();
    const math::Rect2D anchor = getBounds(*frame, "home");
    const math::Rect2D copy = getBounds(*wide->getScreen()->getGui(), "copy");
    EXPECT_EQ(wide->getStyle(), Presentation::kPopover);
    EXPECT_GT(copy.y, anchor.getBottom() + Presentation::kArrowSize);
    EXPECT_LT(copy.y, anchor.getBottom() + 300.0F);
    clickUi(copy.getCenter());
    settle();
    EXPECT_EQ(wide->getResult(), "copy");

    usePhone();
    const std::shared_ptr<Presentation> compact = getNavigation().presentAlert(sharing);
    settle();
    const math::Rect2D display = getUi().getBackend().getLiftedDisplayRect();
    EXPECT_GT(getBounds(*compact->getScreen()->getGui(), "copy").y, display.getCenter().y);
    clickUi({display.getCenter().x, display.y + 8.0F});
    settle();
    EXPECT_EQ(compact->getResult(), "cancel");
}

// A popover floats under the control it points at with its arrow at the middle of the control, and becomes a sheet across the width of a compact screen.
TEST_F(NavigationTest, PointsAPopoverAtItsAnchorAndMakesItASheetOnACompactScreen) {
    const auto info = make("info");
    const std::shared_ptr<Presentation> popover = getNavigation().present(info, {.style = std::string(Presentation::kPopover), .width = 400.0F, .anchor = getArea("home")});
    settle();
    const math::Rect2D anchor = getBounds(*frame, "home");
    const math::Rect2D content = getBounds(*info->getGui(), "open");
    EXPECT_FLOAT_EQ(content.y, anchor.getBottom() + Presentation::kArrowSize);
    EXPECT_FLOAT_EQ(content.width, 400.0F);
    EXPECT_LE(content.x, anchor.getCenter().x);
    popover->dismiss();
    settle();

    usePhone();
    const auto adapted = make("adapted");
    static_cast<void>(getNavigation().present(adapted, {.style = std::string(Presentation::kPopover), .anchor = getArea("home")}));
    settle();
    const math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    EXPECT_FLOAT_EQ(getBounds(*adapted->getGui(), "open").x, safe.x);
    EXPECT_FLOAT_EQ(getBounds(*adapted->getGui(), "open").width, safe.width);
    EXPECT_THROW(static_cast<void>(getNavigation().present(make("lost"), {.style = std::string(Presentation::kPopover)})), std::invalid_argument);
}

// A drawer slides in from the start edge, the right one in a right to left interface, and a drag toward that edge takes it away.
TEST_F(NavigationTest, SlidesADrawerFromTheStartEdgeAndOutByADrag) {
    const std::string tree = R"({"kind": "column", "children": [{"kind": "button", "id": "open", "text": "Inbox"}]})";
    const auto menu = std::make_shared<test::RecordingScreen>(getUi(), "menu", log, tree);
    const std::shared_ptr<Presentation> drawer = getNavigation().present(menu, {.style = std::string(Presentation::kDrawer), .width = 500.0F});
    frames(8);
    const math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    EXPECT_LT(getBounds(*menu->getGui(), "open").x, safe.x);
    settle();
    EXPECT_FLOAT_EQ(getBounds(*menu->getGui(), "open").x, safe.x);

    const math::Vec2 inside{safe.x + 250.0F, safe.getCenter().y};
    dragUi(inside, {inside.x - 300.0F, inside.y});
    settle();
    EXPECT_TRUE(drawer->isDismissed());

    getUi().setDirection(text::Direction::RightToLeft);
    const auto mirrored = std::make_shared<test::RecordingScreen>(getUi(), "mirrored", log, tree);
    const std::shared_ptr<Presentation> start = getNavigation().present(mirrored, {.style = std::string(Presentation::kDrawer), .width = 500.0F});
    settle();
    EXPECT_FLOAT_EQ(getBounds(*mirrored->getGui(), "open").getRight(), safe.getRight());
    clickUi({safe.x + 8.0F, safe.getCenter().y});
    settle();
    EXPECT_TRUE(start->isDismissed());
}

// While the system asks for reduced motion, a drawer fades in where it rests instead of sliding.
TEST_F(NavigationTest, FadesADrawerInPlaceWhileMotionIsReduced) {
    getFixture().device().setAccessibilitySettings({.reducedMotion = true});
    frames(2);
    const auto menu = make("menu");
    static_cast<void>(getNavigation().present(menu, {.style = std::string(Presentation::kDrawer)}));
    frames(4);
    EXPECT_FLOAT_EQ(getBounds(*menu->getGui(), "open").x, getUi().getBackend().getLiftedSafeRect().x);
}

// A sheet that is not modal leaves the frame its input, and the back moves it down to its lowest detent rather than dismissing it.
TEST_F(NavigationTest, LeavesTheAppItsInputUnderASheetThatIsNotModal) {
    usePhone();
    const auto queue = make("queue");
    const std::shared_ptr<Presentation> sheet = getNavigation().present(queue, {.modal = false, .detents = {{.kind = Presentation::Detent::Kind::Height, .height = 200.0F}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    clearEvents();
    clickUi(getBounds(*frame, "home").getCenter());
    EXPECT_EQ(findLastEvent("click").id, "home");
    clearEvents();
    clickUi(getBounds(*queue->getGui(), "open").getCenter());
    EXPECT_EQ(findLastEvent("click").id, "open");

    sheet->setDetent(1);
    settle();
    EXPECT_TRUE(getNavigation().canGoBack());
    EXPECT_TRUE(getNavigation().goBack());
    settle();
    EXPECT_EQ(sheet->getDetent(), 0U);
    EXPECT_FALSE(getNavigation().canGoBack());
    EXPECT_FALSE(getNavigation().goBack());
    EXPECT_FALSE(sheet->isDismissed());
    EXPECT_THROW(static_cast<void>(getNavigation().present(make("card"), {.style = std::string(Presentation::kDialog), .modal = false})), std::invalid_argument);
}

// A form sheet that is not modal shows as a card without detents on a wide screen, so the system back goes past it to the app under it.
TEST_F(NavigationTest, GoesBackPastACardThatIsNotModal) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    stack->push(make("profile"));
    const std::shared_ptr<Presentation> card = getNavigation().present(make("queue"), {.modal = false, .detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}, .detent = 1});
    settle();

    EXPECT_TRUE(getNavigation().goBack());
    settle();
    EXPECT_EQ(stack->size(), 1U);
    EXPECT_FALSE(getNavigation().canGoBack());
    EXPECT_FALSE(card->isDismissed());
}

// The GUIs behind a modal sheet shrink as it nears the top of a compact screen, and stay whole behind a sheet on a wide screen or one that is not modal.
TEST_F(NavigationTest, ShrinksTheGuisBehindASheetNearTheTopOfACompactScreen) {
    const PresentationStyle::Frame phone{.display = {0.0F, 0.0F, 800.0F, 1600.0F}, .safe = {0.0F, 60.0F, 800.0F, 1500.0F}, .radius = 16.0F};
    const PresentationStyle::Frame tablet{.display = {0.0F, 0.0F, 2000.0F, 1500.0F}, .safe = {0.0F, 40.0F, 2000.0F, 1440.0F}, .radius = 16.0F};
    const std::vector<Presentation::Detent> detents{{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}};
    const std::shared_ptr<Presentation> half = getNavigation().present(make("half"), {.detents = detents});
    const std::shared_ptr<Presentation> full = getNavigation().present(make("full"), {.detents = detents, .detent = 1});
    const std::shared_ptr<Presentation> beside = getNavigation().present(make("beside"), {.modal = false, .detents = detents, .detent = 1});
    EXPECT_FLOAT_EQ(half->getLayout(phone).behindScale, 1.0F);
    EXPECT_FLOAT_EQ(full->getLayout(phone).behindScale, Presentation::kBehindScale);
    EXPECT_FLOAT_EQ(full->getLayout(tablet).behindScale, 1.0F);
    EXPECT_FLOAT_EQ(beside->getLayout(phone).behindScale, 1.0F);
    EXPECT_FLOAT_EQ(full->getLayout(phone).surface.y, phone.safe.y + Presentation::kSheetTop);
    EXPECT_FLOAT_EQ(full->getLayout(tablet).surface.width, Presentation::kSheetWidth);
}

// A screen narrower than a form sheet in points is compact whatever the scale of its UI, such as a phone that lays out a wide design, and the sheets and popovers fill its width.
TEST_F(NavigationTest, MakesAScreenCompactByItsWidthInPoints) {
    const PresentationStyle::Frame phone{.display = {0.0F, 0.0F, 1920.0F, 4000.0F}, .safe = {0.0F, 0.0F, 1920.0F, 4000.0F}, .pointsPerUnit = 0.2F, .radius = 16.0F};
    const PresentationStyle::Frame tablet{.display = {0.0F, 0.0F, 1920.0F, 1300.0F}, .safe = {0.0F, 0.0F, 1920.0F, 1300.0F}, .pointsPerUnit = 0.6F, .radius = 16.0F};
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("sheet"), {});
    const std::shared_ptr<Presentation> popover = getNavigation().present(make("popover"), {.style = std::string(Presentation::kPopover), .anchor = getArea("home")});
    EXPECT_TRUE(PresentationStyle::isCompact(phone));
    EXPECT_FLOAT_EQ(sheet->getLayout(phone).surface.width, phone.display.width);
    EXPECT_FALSE(popover->getLayout(phone).arrow.has_value());
    EXPECT_FALSE(PresentationStyle::isCompact(tablet));
    EXPECT_FLOAT_EQ(sheet->getLayout(tablet).surface.width, Presentation::kSheetWidth);
}

// A form sheet on a wide screen rests at no detent, so it shows no grabber and a new detent leaves it where it is, and it is as tall as its screen when every detent fits its screen.
TEST_F(NavigationTest, FloatsACardWithoutDetentsThatFitsItsScreen) {
    const PresentationStyle::Frame tablet{.display = {0.0F, 0.0F, 2000.0F, 1500.0F}, .safe = {0.0F, 40.0F, 2000.0F, 1440.0F}, .radius = 16.0F, .contentHeight = 300.0F};
    const std::vector<Presentation::Detent> detents{{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}};
    const auto queue = make("queue");
    const std::shared_ptr<Presentation> card = getNavigation().present(queue, {.detents = detents});
    const std::shared_ptr<Presentation> picker = getNavigation().present(make("picker"), {.detents = {{.kind = Presentation::Detent::Kind::Fit}}});
    EXPECT_TRUE(card->getLayout(tablet).grabber.isEmpty());
    EXPECT_FLOAT_EQ(card->getLayout(tablet).area.y, card->getLayout(tablet).surface.y);
    EXPECT_FLOAT_EQ(card->getLayout(tablet).surface.height, Presentation::kSheetHeight);
    EXPECT_FLOAT_EQ(picker->getLayout(tablet).surface.height, 300.0F);

    picker->dismiss();
    settle();
    const float rest = getBounds(*queue->getGui(), "open").y;
    card->setDetent(1);
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*queue->getGui(), "open").y, rest);
}

// Screens that stay where they are cost the frames nothing more than the frame alone.
TEST_F(NavigationTest, ShowsStillScreensWithoutAllocating) {
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t frameAlone = measure();
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = getArea("list"), .root = make("home")});
    stack->push(make("profile"));
    settle();
    EXPECT_EQ(measure(), frameAlone);

    const std::shared_ptr<Presentation> queue = getNavigation().present(make("queue"), {.modal = false, .detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("compose"), {.detents = {{.kind = Presentation::Detent::Kind::Fit}, {.kind = Presentation::Detent::Kind::Large}}, .detent = 1});
    const std::shared_ptr<Presentation> popover = getNavigation().present(make("info"), {.style = std::string(Presentation::kPopover), .anchor = getArea("home")});
    settle();
    EXPECT_EQ(measure(), frameAlone);
}

// A sheet that glides to another detent moves its screen without allocating, once it glided there before, so dragging or tapping a sheet costs no more than a still frame.
TEST_F(NavigationTest, GlidesASheetToADetentWithoutAllocating) {
    usePhone();
    const std::shared_ptr<Presentation> sheet = getNavigation().present(make("queue"), {.detents = {{.kind = Presentation::Detent::Kind::Medium}, {.kind = Presentation::Detent::Kind::Large}}});
    settle();
    sheet->setDetent(1);
    settle();
    sheet->setDetent(0);
    settle();

    std::size_t frameAlone = 0;
    {
        const test::AllocationTracker tracker;
        frames(10);
        frameAlone = tracker.getTotal();
    }

    sheet->setDetent(1);
    const test::AllocationTracker gliding;
    frames(10);
    EXPECT_EQ(gliding.getTotal(), frameAlone);
    settle();
    EXPECT_EQ(sheet->getDetent(), 1U);
}

} // namespace haylen::ui
