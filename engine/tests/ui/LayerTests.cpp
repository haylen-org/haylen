#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/layers/LayerStack.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LayerTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A layer of a plugin that covers an area, takes the pointer over it and the keys it is told to take, and writes down what it hears and when it draws.
    class TestLayer final : public Layer {
      public:
        TestLayer(int layerOrder, const math::Rect2D& layerArea, std::string layerName, std::vector<std::string>& drawLog) : order(layerOrder), area(layerArea), name(std::move(layerName)), drawn(drawLog) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return order;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override {
            return area.contains(point);
        }
        bool handlePointer(const PointerEvent& event) override {
            pointers.push_back(event.kind);
            return Layer::handlePointer(event);
        }
        bool handleKey(const KeyEvent& event) override {
            keys.push_back(event);
            if (keyHeard) {
                keyHeard();
            }

            return event.key == takenKey;
        }
        void draw(const DrawContext&) override {
            drawn.push_back(name);
        }

        void takeKey(input::Key key) noexcept {
            takenKey = key;
        }
        void onKey(std::function<void()> action) {
            keyHeard = std::move(action);
        }
        [[nodiscard]] const std::vector<PointerEvent::Kind>& getPointers() const noexcept {
            return pointers;
        }
        [[nodiscard]] const std::vector<KeyEvent>& getKeys() const noexcept {
            return keys;
        }
        [[nodiscard]] bool heard(PointerEvent::Kind kind) const {
            return std::ranges::find(pointers, kind) != pointers.end();
        }
        void forget() noexcept {
            pointers.clear();
            keys.clear();
        }

      private:
        int order = 0;
        math::Rect2D area;
        std::string name;
        std::vector<std::string>& drawn;
        input::Key takenKey = input::Key::Unknown;
        std::function<void()> keyHeard;
        std::vector<PointerEvent::Kind> pointers;
        std::vector<KeyEvent> keys;
    };

    std::shared_ptr<TestLayer> addLayer(int order, const math::Rect2D& area, std::string name) {
        auto layer = std::make_shared<TestLayer>(order, area, std::move(name), drawn);
        getUi().addLayer(layer, owner.getLifetime());
        return layer;
    }

    // The place of a layer in the stack, from the bottom, or the size of the stack for a layer it does not hold.
    [[nodiscard]] std::size_t findLayer(const Layer& layer) {
        const std::span<const LayerStack::Entry> stack = getUi().getLayers().getLayers();
        return static_cast<std::size_t>(std::ranges::find_if(stack, [&layer](const LayerStack::Entry& entry) { return entry.layer.get() == &layer; }) - stack.begin());
    }

    // A button in the top left corner of the screen, with the rest of the screen empty.
    std::shared_ptr<Gui> mountButton() {
        return mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "play", "text": "Play", "width": 300, "height": 120, "align": "start"}]})");
    }

    [[nodiscard]] int countClicks() const {
        return static_cast<int>(countEvents("play:click"));
    }

    core::LifetimeSource owner;
    std::vector<std::string> drawn;
};

TEST_F(LayerTest, OrdersLayersAroundTheGuisAndDrawsThemFromTheBottom) {
    const auto over = addLayer(5, {}, "over");
    const auto under = addLayer(-5, {}, "under");
    const auto later = addLayer(5, {}, "later");
    frames(2);

    // Layers of plugins, such as the one of the panels of 3D, lie among them.
    const std::span<const LayerStack::Entry> stack = getUi().getLayers().getLayers();
    const auto guis = static_cast<std::size_t>(std::ranges::find(stack, Layer::kGuiOrder, &LayerStack::Entry::order) - stack.begin());
    EXPECT_LT(findLayer(*under), guis);
    EXPECT_LT(guis, findLayer(*over));
    EXPECT_LT(findLayer(*over), findLayer(*later));
    ASSERT_LT(findLayer(*later), stack.size());
    EXPECT_EQ(stack.back().order, Layer::kDebugOrder);
    ASSERT_GE(drawn.size(), 3U);
    EXPECT_EQ((std::vector<std::string>(drawn.end() - 3, drawn.end())), (std::vector<std::string>{"under", "over", "later"}));

    EXPECT_THROW(getUi().addLayer(over, {}), std::invalid_argument);
    EXPECT_THROW(getUi().addLayer(nullptr, {}), std::invalid_argument);
    EXPECT_TRUE(getUi().removeLayer(*over));
    EXPECT_FALSE(getUi().removeLayer(*over));

    // A layer leaves the stack once its owner ends.
    owner.end();
    frames();
    const std::size_t count = getUi().getLayers().getLayers().size();
    EXPECT_EQ(findLayer(*under), count);
    EXPECT_EQ(findLayer(*later), count);
}

TEST_F(LayerTest, ALayerAboveTheGuisTakesThePointerFromAButton) {
    auto gui = mountButton();
    frames(2);
    const math::Rect2D button = getBounds(*gui, "play");
    const auto cover = addLayer(10, button, "cover");

    click(button.getCenter());
    EXPECT_EQ(countClicks(), 0);
    EXPECT_TRUE(cover->heard(PointerEvent::Kind::Down));
    EXPECT_TRUE(cover->heard(PointerEvent::Kind::Up));
    EXPECT_TRUE(getUi().isUsingPointer());

    // The router answers as the stage of the UI whether a layer took an event.
    const math::Vec2 place = getEngine().getService<graphics::Viewport>().toFramebuffer(button.getCenter() + getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    EXPECT_TRUE(getUi().getInputRouter().handle(platform::Event{.type = platform::Event::Type::MouseDown, .position = place}));
    EXPECT_TRUE(getUi().getInputRouter().handle(platform::Event{.type = platform::Event::Type::MouseUp, .position = place}));
    EXPECT_FALSE(getUi().getInputRouter().handle(platform::Event{.type = platform::Event::Type::Resized}));

    EXPECT_TRUE(getUi().removeLayer(*cover));
    click(button.getCenter());
    EXPECT_EQ(countClicks(), 1);
}

TEST_F(LayerTest, ALayerUnderTheGuisHearsOnlyWhatTheGuisLeave) {
    auto gui = mountButton();
    frames(2);
    const math::Rect2D button = getBounds(*gui, "play");
    const auto ground = addLayer(-10, {0.0F, 0.0F, 1920.0F, 1080.0F}, "ground");

    click(button.getCenter());
    EXPECT_EQ(countClicks(), 1);
    EXPECT_FALSE(ground->heard(PointerEvent::Kind::Down));

    // A press on empty space goes past the GUIs to the layer under them, which keeps it until it is released.
    ground->forget();
    click({1500.0F, 900.0F});
    EXPECT_TRUE(ground->heard(PointerEvent::Kind::Down));
    EXPECT_TRUE(ground->heard(PointerEvent::Kind::Up));
    EXPECT_EQ(countClicks(), 1);
    EXPECT_TRUE(getUi().isUsingPointer());

    // The GUIs let go of the press that the layer under them took, so the button still clicks after it.
    click(button.getCenter());
    EXPECT_EQ(countClicks(), 2);
}

// A play area shows what the app draws, so the layers under the GUIs hear the pointers over it, while a control in front of the area keeps its own. A press that nothing under the area takes focuses the area.
TEST_F(LayerTest, ALayerUnderAPlayAreaHearsThePointersOverIt) {
    const auto gui = mount(R"({"kind": "stack", "children": [{"kind": "playArea", "id": "game", "width": 800, "height": 600}, {"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    const math::Vec2 button = getBounds(*gui, "play").getCenter();
    const math::Rect2D game = getBounds(*gui, "game");
    const math::Vec2 free{game.x + 10.0F, game.getBottom() - 10.0F};
    ASSERT_FALSE(getBounds(*gui, "play").contains(free));
    click(free);
    EXPECT_TRUE(getComponent(*gui, "game").getInteraction().has(InteractionState::State::Focused));

    const auto ground = addLayer(-10, {0.0F, 0.0F, 1920.0F, 1080.0F}, "ground");
    click(free);
    EXPECT_TRUE(ground->heard(PointerEvent::Kind::Down));
    EXPECT_TRUE(ground->heard(PointerEvent::Kind::Up));

    ground->forget();
    click(button);
    EXPECT_FALSE(ground->heard(PointerEvent::Kind::Down));
}

TEST_F(LayerTest, ALayerThatLetsAPressPassHearsItCancelled) {
    auto gui = mountButton();
    frames(2);
    const auto above = addLayer(10, {}, "above");
    const auto ground = addLayer(-10, {0.0F, 0.0F, 1920.0F, 1080.0F}, "ground");

    click({1500.0F, 900.0F});
    EXPECT_TRUE(above->heard(PointerEvent::Kind::Down));
    EXPECT_TRUE(above->heard(PointerEvent::Kind::Cancel));
    EXPECT_FALSE(above->heard(PointerEvent::Kind::Up));
    EXPECT_TRUE(ground->heard(PointerEvent::Kind::Up));
}

// A plugin may free a layer as soon as it left the stack, also when another layer took it out as it heard the same key.
TEST_F(LayerTest, ALayerThatAnotherOneTakesOutHearsNoMoreOfTheKey) {
    const auto hint = addLayer(9, {}, "hint");
    const auto dialog = addLayer(10, {}, "dialog");
    dialog->onKey([&] { static_cast<void>(getUi().removeLayer(*hint)); });
    frames(2);
    key(input::Key::Q);
    EXPECT_FALSE(dialog->getKeys().empty());
    EXPECT_TRUE(hint->getKeys().empty());
}

TEST_F(LayerTest, AnswersWhetherTheUiUsesThePointerAndTheKeyboard) {
    auto gui = mountButton();
    frames(2);
    const math::Rect2D button = getBounds(*gui, "play");
    EXPECT_FALSE(getUi().isUsingPointer());
    EXPECT_FALSE(getUi().isUsingKeyboard());

    pointer(platform::Event::Type::MouseMove, button.getCenter());
    frames(2);
    EXPECT_TRUE(getUi().isUsingPointer());

    pointer(platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    EXPECT_FALSE(getUi().isUsingPointer());

    // A layer of a plugin uses the pointer over what it covers, and the keyboard while it holds a key it took.
    const auto panel = addLayer(10, {1400.0F, 800.0F, 200.0F, 200.0F}, "panel");
    frames();
    EXPECT_TRUE(getUi().isUsingPointer());
    panel->takeKey(input::Key::F2);

    platform::Event down{.type = platform::Event::Type::KeyDown, .key = input::Key::F2};
    getEngine().handleEvent(down);
    frames();
    EXPECT_TRUE(getUi().isUsingKeyboard());
    ASSERT_FALSE(panel->getKeys().empty());
    EXPECT_TRUE(panel->getKeys().back().down);

    platform::Event up{.type = platform::Event::Type::KeyUp, .key = input::Key::F2};
    getEngine().handleEvent(up);
    frames();
    EXPECT_FALSE(getUi().isUsingKeyboard());
    EXPECT_FALSE(panel->getKeys().back().down);

    pointer(platform::Event::Type::MouseLeave, {});
    frames();
    EXPECT_FALSE(getUi().isUsingPointer());
}

// The interface covers the points under what its GUIs and layers drew, wherever the pointers are, and leaves free those of empty space and of a play area.
TEST_F(LayerTest, CoversWhatItDrewWhereverThePointersAre) {
    const auto gui = mount(R"({"kind": "stack", "children": [{"kind": "playArea", "id": "game", "width": 800, "height": 600}, {"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    const math::Vec2 origin = getEngine().getService<graphics::Viewport>().getVisibleRect().getMin();
    const math::Rect2D game = getBounds(*gui, "game");
    const math::Vec2 empty{1500.0F, 900.0F};
    EXPECT_TRUE(getUi().isCovering(origin + getBounds(*gui, "play").getCenter()));
    EXPECT_FALSE(getUi().isCovering(origin + math::Vec2{game.x + 10.0F, game.getBottom() - 10.0F}));
    EXPECT_FALSE(getUi().isCovering(origin + empty));

    const auto panel = addLayer(10, {1400.0F, 800.0F, 200.0F, 200.0F}, "panel");
    EXPECT_TRUE(getUi().isCovering(origin + empty));
}

// A finger that presses on the UI is the UI's while it is down and in the frame it lifts, as the app reads it as ended then, a finger on empty space is the app's, and neither changes the answer for the mouse.
TEST_F(LayerTest, AnswersForEachFinger) {
    auto gui = mountButton();
    frames(2);
    const math::Vec2 button = getBounds(*gui, "play").getCenter();
    const math::Vec2 empty{1500.0F, 900.0F};

    touch(platform::Event::Type::TouchBegan, 1, button);
    touch(platform::Event::Type::TouchBegan, 2, empty);
    frames();
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_FALSE(getUi().isUsingPointer(2));
    EXPECT_FALSE(getUi().isUsingPointer(3));
    EXPECT_FALSE(getUi().isUsingPointer());

    touch(platform::Event::Type::TouchEnded, 1, button);
    touch(platform::Event::Type::TouchEnded, 2, empty);
    frames();
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_FALSE(getUi().isUsingPointer(2));

    frames();
    EXPECT_FALSE(getUi().isUsingPointer(1));
}

// What a finger held lies elsewhere once the phone turned, so the slider keeps its value until another press.
TEST_F(LayerTest, EndsThePressOfAFingerWhenTheScreenTurns) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "slider", "id": "volume", "value": 0.5}]})");
    const math::Vec2 middle = getBounds(*gui, "volume").getCenter();
    touch(platform::Event::Type::TouchBegan, 1, middle);
    frames(2);
    touch(platform::Event::Type::TouchMoved, 1, middle + math::Vec2{40.0F, 0.0F});
    frames(2);
    const double held = gui->getProperties("volume").value().at("value").get<double>();
    ASSERT_GT(held, 0.5);

    getFixture().device().resize({720.0F, 1280.0F});
    frames(3);
    EXPECT_EQ(gui->getProperties("volume").value().at("value").get<double>(), held);

    // The finger reports a place at the start of the slider, which only a press of its own may set.
    const math::Rect2D turned = getBounds(*gui, "volume");
    const math::Vec2 start{turned.x + 4.0F, turned.getCenter().y};
    touch(platform::Event::Type::TouchMoved, 1, start);
    touch(platform::Event::Type::TouchEnded, 1, start);
    frames(3);
    EXPECT_EQ(gui->getProperties("volume").value().at("value").get<double>(), held);

    click(start);
    EXPECT_LT(gui->getProperties("volume").value().at("value").get<double>(), 0.5);
}

} // namespace haylen::ui
