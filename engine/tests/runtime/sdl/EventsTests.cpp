#include <gtest/gtest.h>

#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Gui.hpp"
#include "runtime/sdl/Events.hpp"
#include "support/UiFixture.hpp"

namespace haylen::platform::sdl {

class EventsTest : public ::testing::Test {
  protected:
    [[nodiscard]] static SDL_Event makeEvent(SDL_EventType type) {
        SDL_Event event{};
        event.type = type;
        return event;
    }

    [[nodiscard]] static SDL_Event makeFinger(SDL_EventType type, SDL_FingerID id, float x, float y) {
        SDL_Event event = makeEvent(type);
        event.tfinger.fingerID = id;
        event.tfinger.x = x;
        event.tfinger.y = y;
        return event;
    }

    [[nodiscard]] std::vector<platform::Event> translate(const SDL_Event& source, Events::Context context = {}) {
        std::vector<platform::Event> translated;
        events.translate(source, context, translated);
        return translated;
    }

    Events events;
};

// SDL still delivers the events it queued for a window after the window went away, such as the focus that the window of an output loses as it closes, and those events belong to no window of the app, while the events of a window that lives and of no window do.
TEST_F(EventsTest, TellsTheEventsOfAWindowThatClosedApart) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    SDL_Window* output = SDL_CreateWindow("output", 64, 64, SDL_WINDOW_HIDDEN);
    ASSERT_NE(output, nullptr) << SDL_GetError();

    SDL_Event focus = makeEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    focus.window.windowID = SDL_GetWindowID(output);
    SDL_Event key = makeEvent(SDL_EVENT_KEY_DOWN);
    key.key.windowID = focus.window.windowID;
    EXPECT_EQ(Events::getWindowId(focus), focus.window.windowID);
    EXPECT_FALSE(Events::isOfClosedWindow(focus));
    EXPECT_FALSE(Events::isOfClosedWindow(key));

    SDL_DestroyWindow(output);
    EXPECT_TRUE(Events::isOfClosedWindow(focus));
    EXPECT_TRUE(Events::isOfClosedWindow(key));
    EXPECT_FALSE(Events::isOfClosedWindow(makeEvent(SDL_EVENT_GAMEPAD_ADDED)));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

TEST_F(EventsTest, TranslatesKeysByTheirPlaceOnTheKeyboard) {
    SDL_Event key = makeEvent(SDL_EVENT_KEY_DOWN);
    key.key.scancode = SDL_SCANCODE_A;
    key.key.down = true;
    key.key.repeat = true;
    key.key.mod = SDL_KMOD_LSHIFT | SDL_KMOD_RCTRL | SDL_KMOD_LALT | SDL_KMOD_RGUI;
    const std::vector<platform::Event> down = translate(key);
    ASSERT_EQ(down.size(), 1U);
    EXPECT_EQ(down[0].type, platform::Event::Type::KeyDown);
    EXPECT_EQ(down[0].key, input::Key::A);
    EXPECT_TRUE(down[0].repeat);
    EXPECT_EQ(down[0].modifiers, (input::KeyModifiers{.shift = true, .control = true, .alt = true, .super = true}));

    key.type = SDL_EVENT_KEY_UP;
    key.key.down = false;
    key.key.scancode = SDL_SCANCODE_KP_ENTER;
    key.key.mod = SDL_KMOD_NONE;
    const std::vector<platform::Event> up = translate(key);
    ASSERT_EQ(up.size(), 1U);
    EXPECT_EQ(up[0].type, platform::Event::Type::KeyUp);
    EXPECT_EQ(up[0].key, input::Key::KeypadEnter);
    EXPECT_EQ(up[0].modifiers, input::KeyModifiers{});

    key.key.scancode = SDL_SCANCODE_MEDIA_PLAY;
    EXPECT_TRUE(translate(key).empty());
}

// The release of a key that the app heard go down reaches it also while the native field of a text field holds the keyboard, which the translation tells by the keys it holds, so no key stays down in the app.
TEST_F(EventsTest, HoldsTheKeysThatWentDownUntilTheyComeUp) {
    SDL_Event key = makeEvent(SDL_EVENT_KEY_DOWN);
    key.key.scancode = SDL_SCANCODE_W;
    key.key.down = true;
    EXPECT_FALSE(events.isHeld(SDL_SCANCODE_W));
    ASSERT_EQ(translate(key).size(), 1U);
    EXPECT_TRUE(events.isHeld(SDL_SCANCODE_W));
    EXPECT_FALSE(events.isHeld(SDL_SCANCODE_S));

    key.type = SDL_EVENT_KEY_UP;
    key.key.down = false;
    ASSERT_EQ(translate(key).size(), 1U);
    EXPECT_FALSE(events.isHeld(SDL_SCANCODE_W));
}

TEST_F(EventsTest, TurnsTextIntoOneCharacterPerCodePoint) {
    char text[] = "a\xC3\xA9\xF0\x9F\x98\x80";
    SDL_Event input = makeEvent(SDL_EVENT_TEXT_INPUT);
    input.text.text = text;
    const std::vector<platform::Event> characters = translate(input, {.modifiers = SDL_KMOD_SHIFT});
    ASSERT_EQ(characters.size(), 3U);
    EXPECT_EQ(characters[0].character, U'a');
    EXPECT_EQ(characters[1].character, U'é');
    EXPECT_EQ(characters[2].character, U'\U0001F600');
    EXPECT_TRUE(characters[2].modifiers.shift);
}

// Each key of Windows and Linux reaches the app as its key and as the text it types, and a field of the UI types the text once, whatever key brought it.
TEST_F(EventsTest, TypesEachKeyOnceIntoAFieldOfTheUi) {
    test::UiFixture ui;
    auto gui = ui.mount(R"({"kind": "textField", "id": "name"})");
    ui.click(*gui, "name");

    for (const auto& [scancode, text] : {std::pair{SDL_SCANCODE_O, "o"}, std::pair{SDL_SCANCODE_I, "i"}}) {
        SDL_Event key = makeEvent(SDL_EVENT_KEY_DOWN);
        key.key.scancode = scancode;
        key.key.down = true;
        std::string typed = text;
        SDL_Event input = makeEvent(SDL_EVENT_TEXT_INPUT);
        input.text.text = typed.c_str();
        SDL_Event release = key;
        release.type = SDL_EVENT_KEY_UP;
        release.key.down = false;

        for (const SDL_Event& source : {key, input, release}) {
            for (const platform::Event& event : translate(source)) {
                ui.getEngine().handleEvent(event);
            }

            ui.frames();
        }
    }

    EXPECT_EQ(ui.findLastEvent("change").value, (core::Json{{"value", "oi"}}));
}

TEST_F(EventsTest, PlacesTheMouseInFramebufferPixels) {
    SDL_Event button = makeEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    button.button.button = SDL_BUTTON_RIGHT;
    button.button.x = 10.0F;
    button.button.y = 20.0F;
    const std::vector<platform::Event> pressed = translate(button, {.density = 2.0F, .modifiers = SDL_KMOD_ALT});
    ASSERT_EQ(pressed.size(), 1U);
    EXPECT_EQ(pressed[0].type, platform::Event::Type::MouseDown);
    EXPECT_EQ(pressed[0].mouseButton, input::MouseButton::Right);
    EXPECT_EQ(pressed[0].position, math::Vec2(20.0F, 40.0F));
    EXPECT_TRUE(pressed[0].modifiers.alt);

    button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    button.button.button = SDL_BUTTON_MIDDLE;
    const std::vector<platform::Event> released = translate(button);
    ASSERT_EQ(released.size(), 1U);
    EXPECT_EQ(released[0].mouseButton, input::MouseButton::Middle);
    button.button.button = SDL_BUTTON_X1;
    ASSERT_EQ(translate(button).size(), 1U);
    EXPECT_EQ(translate(button)[0].mouseButton, input::MouseButton::Back);
    button.button.button = SDL_BUTTON_X2 + 1;
    EXPECT_TRUE(translate(button).empty()) << "The engine names no button past the forward one.";

    SDL_Event motion = makeEvent(SDL_EVENT_MOUSE_MOTION);
    motion.motion.x = 5.0F;
    motion.motion.y = 6.0F;
    motion.motion.xrel = 3.0F;
    motion.motion.yrel = -2.0F;
    const std::vector<platform::Event> moved = translate(motion, {.density = 2.0F});
    ASSERT_EQ(moved.size(), 1U);
    EXPECT_EQ(moved[0].position, math::Vec2(10.0F, 12.0F));
    EXPECT_EQ(moved[0].delta, math::Vec2(6.0F, -4.0F));
    EXPECT_EQ(moved[0].rawDelta, math::Vec2{}) << "A move reports raw counts only while the lock of the mouse asks for them.";

    const std::vector<platform::Event> counted = translate(motion, {.density = 2.0F, .rawMotion = true});
    ASSERT_EQ(counted.size(), 1U);
    EXPECT_EQ(counted[0].delta, math::Vec2(6.0F, -4.0F));
    EXPECT_EQ(counted[0].rawDelta, math::Vec2(3.0F, -2.0F)) << "The raw delta keeps the counts of the mouse as SDL reports them.";
}

TEST_F(EventsTest, ScrollsWheelsLeftAndUpWithPositiveSteps) {
    SDL_Event wheel = makeEvent(SDL_EVENT_MOUSE_WHEEL);
    wheel.wheel.x = 1.0F;
    wheel.wheel.y = 2.0F;
    const std::vector<platform::Event> scrolled = translate(wheel);
    ASSERT_EQ(scrolled.size(), 1U);
    EXPECT_EQ(scrolled[0].scroll, math::Vec2(-1.0F, 2.0F));
    EXPECT_FALSE(scrolled[0].preciseScroll);
    EXPECT_EQ(scrolled[0].scrollPhase, platform::Event::ScrollPhase::None);
}

// The windows of the outputs of an app translate the pointer as the window of the app does, with the same buttons, the same direction of the wheel and the modifiers held, in their own units.
TEST_F(EventsTest, TranslatesThePointerOfEveryWindowAlike) {
    SDL_Event wheel = makeEvent(SDL_EVENT_MOUSE_WHEEL);
    wheel.wheel.x = 1.0F;
    wheel.wheel.y = 2.0F;
    wheel.wheel.mouse_x = 4.0F;
    wheel.wheel.mouse_y = 8.0F;
    const std::optional<platform::Event> scrolled = Events::translatePointer(wheel, 0.5F, SDL_KMOD_LSHIFT, false);
    ASSERT_TRUE(scrolled.has_value());
    EXPECT_EQ(scrolled->type, platform::Event::Type::MouseScroll);
    EXPECT_EQ(scrolled->scroll, math::Vec2(-1.0F, 2.0F));
    EXPECT_EQ(scrolled->position, math::Vec2(2.0F, 4.0F));
    EXPECT_TRUE(scrolled->modifiers.shift);

    SDL_Event button = makeEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    button.button.button = SDL_BUTTON_X2;
    const std::optional<platform::Event> side = Events::translatePointer(button, 1.0F, SDL_KMOD_NONE, false);
    ASSERT_TRUE(side.has_value());
    EXPECT_EQ(side->mouseButton, input::MouseButton::Forward);
    button.button.button = SDL_BUTTON_LEFT;
    const std::optional<platform::Event> pressed = Events::translatePointer(button, 1.0F, SDL_KMOD_RCTRL, false);
    ASSERT_TRUE(pressed.has_value());
    EXPECT_TRUE(pressed->modifiers.control);
    EXPECT_FALSE(Events::translatePointer(makeEvent(SDL_EVENT_KEY_DOWN), 1.0F, SDL_KMOD_NONE, false).has_value());
}

// The app keeps its focus while the keyboard goes from its window to the window of an output and back, and loses it once the keyboard leaves through the window of an output.
TEST_F(EventsTest, LosesTheFocusOnceTheKeyboardLeavesEveryWindowOfTheApp) {
    const std::vector<platform::Event> gained = translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_GAINED), {.appHoldsKeyboard = true});
    ASSERT_EQ(gained.size(), 1U);
    EXPECT_EQ(gained[0].type, platform::Event::Type::FocusGained);
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_LOST), {.appHoldsKeyboard = true}).empty());
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_GAINED), {.appHoldsKeyboard = true}).empty());

    const std::vector<platform::Event> lost = translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_LOST), {.appHoldsKeyboard = false});
    ASSERT_EQ(lost.size(), 1U);
    EXPECT_EQ(lost[0].type, platform::Event::Type::FocusLost);
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_LOST), {.appHoldsKeyboard = false}).empty());

    const std::vector<platform::Event> back = translate(makeEvent(SDL_EVENT_WINDOW_FOCUS_GAINED), {.appHoldsKeyboard = true});
    ASSERT_EQ(back.size(), 1U);
    EXPECT_EQ(back[0].type, platform::Event::Type::FocusGained);
}

TEST_F(EventsTest, HandsEveryFingerWithEachChange) {
    const Events::Context context{.framebuffer = {200.0F, 100.0F}};
    const std::vector<platform::Event> first = translate(makeFinger(SDL_EVENT_FINGER_DOWN, 7, 0.5F, 0.5F), context);
    ASSERT_EQ(first.size(), 1U);
    EXPECT_EQ(first[0].type, platform::Event::Type::TouchBegan);
    ASSERT_EQ(first[0].touchCount, 1U);
    EXPECT_EQ(first[0].touches[0].position, math::Vec2(100.0F, 50.0F));

    const std::vector<platform::Event> second = translate(makeFinger(SDL_EVENT_FINGER_DOWN, 9, 0.25F, 1.0F), context);
    ASSERT_EQ(second.size(), 1U);
    ASSERT_EQ(second[0].touchCount, 2U);
    EXPECT_FALSE(second[0].touches[0].changed);
    EXPECT_TRUE(second[0].touches[1].changed);
    EXPECT_EQ(second[0].touches[1].id, 9U);

    const std::vector<platform::Event> moved = translate(makeFinger(SDL_EVENT_FINGER_MOTION, 7, 0.0F, 0.0F), context);
    ASSERT_EQ(moved.size(), 1U);
    EXPECT_EQ(moved[0].type, platform::Event::Type::TouchMoved);
    EXPECT_TRUE(moved[0].touches[0].changed);
    EXPECT_EQ(moved[0].touches[0].position, math::Vec2(0.0F, 0.0F));

    const std::vector<platform::Event> lifted = translate(makeFinger(SDL_EVENT_FINGER_UP, 7, 0.0F, 0.0F), context);
    ASSERT_EQ(lifted.size(), 1U);
    EXPECT_EQ(lifted[0].type, platform::Event::Type::TouchEnded);
    EXPECT_EQ(lifted[0].touchCount, 2U);

    const std::vector<platform::Event> cancelled = translate(makeFinger(SDL_EVENT_FINGER_CANCELED, 9, 0.0F, 0.0F), context);
    ASSERT_EQ(cancelled.size(), 1U);
    EXPECT_EQ(cancelled[0].type, platform::Event::Type::TouchCancelled);
    ASSERT_EQ(cancelled[0].touchCount, 1U);
    EXPECT_EQ(cancelled[0].touches[0].id, 9U);

    EXPECT_TRUE(translate(makeFinger(SDL_EVENT_FINGER_MOTION, 9, 0.0F, 0.0F), context).empty());
}

// SDL sends what a pen reports before each change, a pen that touches the screen through a finger of its own touch device, and a pen that hovers as the pen alone.
TEST_F(EventsTest, CarriesWhatAPenReportsWithItsTouchAndItsHover) {
    const Events::Context context{.density = 2.0F, .framebuffer = {200.0F, 100.0F}};
    SDL_Event entered = makeEvent(SDL_EVENT_PEN_PROXIMITY_IN);
    entered.pproximity.which = 4;
    const std::vector<platform::Event> enter = translate(entered, context);
    ASSERT_EQ(enter.size(), 1U);
    EXPECT_EQ(enter[0].type, platform::Event::Type::MouseEnter);
    EXPECT_TRUE(enter[0].fromPen);

    SDL_Event axis = makeEvent(SDL_EVENT_PEN_AXIS);
    axis.paxis.which = 4;
    axis.paxis.axis = SDL_PEN_AXIS_XTILT;
    axis.paxis.value = 90.0F;
    EXPECT_TRUE(translate(axis, context).empty());

    SDL_Event hovered = makeEvent(SDL_EVENT_PEN_MOTION);
    hovered.pmotion.which = 4;
    hovered.pmotion.x = 10.0F;
    hovered.pmotion.y = 5.0F;
    const std::vector<platform::Event> hover = translate(hovered, context);
    ASSERT_EQ(hover.size(), 1U);
    EXPECT_EQ(hover[0].type, platform::Event::Type::MouseMove);
    EXPECT_TRUE(hover[0].fromPen);
    EXPECT_EQ(hover[0].position, math::Vec2(20.0F, 10.0F));
    EXPECT_FLOAT_EQ(hover[0].pen.tilt.x, math::Math::kHalfPi);

    SDL_Event down = makeEvent(SDL_EVENT_PEN_DOWN);
    down.ptouch.which = 4;
    EXPECT_TRUE(translate(down, context).empty());
    axis.paxis.axis = SDL_PEN_AXIS_PRESSURE;
    axis.paxis.value = 0.75F;
    EXPECT_TRUE(translate(axis, context).empty());

    SDL_Event tip = makeFinger(SDL_EVENT_FINGER_DOWN, 1, 0.5F, 0.5F);
    tip.tfinger.touchID = SDL_PEN_TOUCHID;
    const std::vector<platform::Event> touch = translate(tip, context);
    ASSERT_EQ(touch.size(), 1U);
    ASSERT_EQ(touch[0].touchCount, 1U);
    EXPECT_TRUE(touch[0].touches[0].fromPen);
    EXPECT_EQ(touch[0].touches[0].pen.pressure, 0.75F);
    EXPECT_FLOAT_EQ(touch[0].touches[0].pen.tilt.x, math::Math::kHalfPi);

    hovered.pmotion.pen_state = SDL_PEN_INPUT_DOWN;
    EXPECT_TRUE(translate(hovered, context).empty()) << "A pen that touches the screen moves as its touch.";

    const std::vector<platform::Event> finger = translate(makeFinger(SDL_EVENT_FINGER_DOWN, 7, 0.1F, 0.1F), context);
    ASSERT_EQ(finger.size(), 1U);
    EXPECT_FALSE(finger[0].touches[1].fromPen);

    SDL_Event left = makeEvent(SDL_EVENT_PEN_PROXIMITY_OUT);
    left.pproximity.which = 4;
    const std::vector<platform::Event> leave = translate(left, context);
    ASSERT_EQ(leave.size(), 1U);
    EXPECT_EQ(leave[0].type, platform::Event::Type::MouseLeave);
    EXPECT_TRUE(leave[0].fromPen);
}

TEST_F(EventsTest, ResumesOnlyAWindowThatWasMinimized) {
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_RESTORED)).empty());
    const std::vector<platform::Event> minimized = translate(makeEvent(SDL_EVENT_WINDOW_MINIMIZED));
    ASSERT_EQ(minimized.size(), 1U);
    EXPECT_EQ(minimized[0].type, platform::Event::Type::Suspended);
    const std::vector<platform::Event> restored = translate(makeEvent(SDL_EVENT_WINDOW_RESTORED));
    ASSERT_EQ(restored.size(), 1U);
    EXPECT_EQ(restored[0].type, platform::Event::Type::Resumed);
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_RESTORED)).empty());
}

TEST_F(EventsTest, TranslatesTheWindowAndTheApp) {
    const std::vector<std::pair<SDL_EventType, platform::Event::Type>> mapping{
        {SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, platform::Event::Type::Resized}, {SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED, platform::Event::Type::Resized}, {SDL_EVENT_WINDOW_METAL_VIEW_RESIZED, platform::Event::Type::Resized}, {SDL_EVENT_WINDOW_FOCUS_GAINED, platform::Event::Type::FocusGained}, {SDL_EVENT_WINDOW_FOCUS_LOST, platform::Event::Type::FocusLost}, {SDL_EVENT_WINDOW_MOUSE_ENTER, platform::Event::Type::MouseEnter}, {SDL_EVENT_WINDOW_MOUSE_LEAVE, platform::Event::Type::MouseLeave}, {SDL_EVENT_WINDOW_CLOSE_REQUESTED, platform::Event::Type::QuitRequested}, {SDL_EVENT_QUIT, platform::Event::Type::QuitRequested}, {SDL_EVENT_WILL_ENTER_BACKGROUND, platform::Event::Type::FocusLost}, {SDL_EVENT_DID_ENTER_BACKGROUND, platform::Event::Type::Suspended}, {SDL_EVENT_WILL_ENTER_FOREGROUND, platform::Event::Type::Resumed}, {SDL_EVENT_DID_ENTER_FOREGROUND, platform::Event::Type::FocusGained},
    };

    for (const auto& [source, expected] : mapping) {
        const std::vector<platform::Event> translated = translate(makeEvent(source));
        ASSERT_EQ(translated.size(), 1U) << source;
        EXPECT_EQ(translated[0].type, expected) << source;
    }

    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WINDOW_MOVED)).empty());
}

// SDL reports where a drag is, a file of a drop at a time and the end of every drag, also one that left the window or that carried text, and reports the links and files that open the app as files without a window.
TEST_F(EventsTest, GathersTheFilesOfADropOnTheWindow) {
    using Kind = FileDropRelay::News::Kind;
    // clang-format off
    const auto report = [this](SDL_EventType type, SDL_WindowID window, const char* data = nullptr) {
        SDL_DropEvent drop{};
        drop.type = type;
        drop.windowID = window;
        drop.x = 30.0F;
        drop.y = 20.0F;
        drop.data = data;
        return events.takeDrop(drop, 2.0F);
    };
    // clang-format on

    const std::optional<FileDropRelay::News> moved = report(SDL_EVENT_DROP_POSITION, 7);
    ASSERT_TRUE(moved.has_value());
    EXPECT_EQ(moved->kind, Kind::Moved);
    EXPECT_EQ(moved->drop.position, math::Vec2(60.0F, 40.0F));
    EXPECT_FALSE(report(SDL_EVENT_DROP_TEXT, 7, "Harbor").has_value());
    const std::optional<FileDropRelay::News> left = report(SDL_EVENT_DROP_COMPLETE, 7);
    ASSERT_TRUE(left.has_value());
    EXPECT_EQ(left->kind, Kind::Left);
    EXPECT_FALSE(report(SDL_EVENT_DROP_FILE, 0, "/levels/opened.level").has_value());

    EXPECT_FALSE(report(SDL_EVENT_DROP_FILE, 7, "/levels/a.level").has_value());
    EXPECT_FALSE(report(SDL_EVENT_DROP_FILE, 7, "/levels/b.level").has_value());
    const std::optional<FileDropRelay::News> dropped = report(SDL_EVENT_DROP_COMPLETE, 7);
    ASSERT_TRUE(dropped.has_value());
    EXPECT_EQ(dropped->kind, Kind::Dropped);
    EXPECT_EQ(dropped->drop.paths, (std::vector<std::string>{"/levels/a.level", "/levels/b.level"}));
    EXPECT_EQ(dropped->drop.position, math::Vec2(60.0F, 40.0F));
}

TEST_F(EventsTest, ReportsEachStateOfTheAppOnce) {
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_DID_ENTER_FOREGROUND)).empty());
    const std::vector<platform::Event> leaving = translate(makeEvent(SDL_EVENT_WILL_ENTER_BACKGROUND));
    ASSERT_EQ(leaving.size(), 1U);
    EXPECT_EQ(leaving[0].type, platform::Event::Type::FocusLost);
    EXPECT_TRUE(translate(makeEvent(SDL_EVENT_WILL_ENTER_BACKGROUND)).empty());
    const std::vector<platform::Event> returned = translate(makeEvent(SDL_EVENT_DID_ENTER_FOREGROUND));
    ASSERT_EQ(returned.size(), 1U);
    EXPECT_EQ(returned[0].type, platform::Event::Type::FocusGained);
}

} // namespace haylen::platform::sdl
