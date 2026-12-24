#include <gtest/gtest.h>

#include <optional>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>

#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/sdl/Events.hpp"
#include "runtime/sdl/HeldModifiers.hpp"

namespace haylen::platform::sdl {

// SDL fills its queue with the keys and the mouse of a whole frame before the app takes the first event, so its own state is the one at the end of the frame.
class HeldModifiersTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(SDL_Init(SDL_INIT_EVENTS)) << SDL_GetError();
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        SDL_SetModState(SDL_KMOD_NONE);
        modifiers.start();
    }

    void TearDown() override {
        SDL_SetModState(SDL_KMOD_NONE);
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    }

    static void push(SDL_EventType type) {
        SDL_Event event{};
        event.type = type;
        event.button.button = SDL_BUTTON_LEFT;
        ASSERT_TRUE(SDL_PushEvent(&event)) << SDL_GetError();
    }

    // Takes every event of the queue in its order, as a frame does, and returns the modifiers of each event of the mouse.
    [[nodiscard]] std::vector<input::KeyModifiers> drain() {
        std::vector<input::KeyModifiers> found;
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (modifiers.take(event)) {
                continue;
            }

            if (const std::optional<platform::Event> pointer = Events::translatePointer(event, 1.0F, modifiers.get(), false)) {
                found.push_back(pointer->modifiers);
            }
        }

        return found;
    }

    HeldModifiers modifiers;
};

// A Shift that goes up in the frame of the click still belongs to the press, and not to the release that came after it.
TEST_F(HeldModifiersTest, GivesEachEventTheModifiersHeldAsItCame) {
    SDL_SetModState(SDL_KMOD_LSHIFT);
    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    SDL_SetModState(SDL_KMOD_NONE);
    push(SDL_EVENT_MOUSE_BUTTON_UP);
    SDL_SetModState(SDL_KMOD_RCTRL);
    push(SDL_EVENT_MOUSE_MOTION);
    push(SDL_EVENT_MOUSE_MOTION);

    const input::KeyModifiers shift{.shift = true};
    const input::KeyModifiers control{.control = true};
    EXPECT_EQ(drain(), (std::vector<input::KeyModifiers>{shift, {}, control, control}));

    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    EXPECT_EQ(drain(), std::vector<input::KeyModifiers>{control});
}

// A page names the modifiers of each event, so a key that went down or up while another window had the keyboard counts, and the right key that SDL knows stays the right one.
TEST_F(HeldModifiersTest, TakesTheModifiersThatTheSystemNames) {
    SDL_SetModState(SDL_KMOD_RSHIFT | SDL_KMOD_LALT | SDL_KMOD_CAPS);
    HeldModifiers::correct({.shift = true, .super = true});
    EXPECT_EQ(SDL_GetModState(), SDL_KMOD_RSHIFT | SDL_KMOD_LGUI | SDL_KMOD_CAPS);

    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    EXPECT_EQ(drain(), (std::vector<input::KeyModifiers>{{.shift = true, .super = true}}));
}

} // namespace haylen::platform::sdl
