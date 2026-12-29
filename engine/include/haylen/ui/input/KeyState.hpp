#pragma once

#include <array>
#include <bitset>
#include <cstddef>

#include "haylen/input/Controls.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/input/KeyEvent.hpp"

namespace haylen::ui {

// The keys of the keyboard and the navigation actions as the UI reads them in a frame: which are down, which went down since the last frame and which repeat while held. A key repeats as the system repeats it where the platform reports its repeats, at the delay and rate that the person set there, and at those of `kKeyRepeatDelay` and `kKeyRepeatRate` elsewhere. A navigation action repeats with the key that holds it, and at `kNavigationRepeatDelay` and `kNavigationRepeatRate` while a gamepad, a stick or a remote holds it, long enough that a press never moves the focus twice. A key that goes down and up between two frames still reads as pressed in the next frame.
class KeyState final {
  public:
    static constexpr float kKeyRepeatDelay = 0.275F;
    static constexpr float kKeyRepeatRate = 0.05F;
    static constexpr float kNavigationRepeatDelay = 0.4F;
    static constexpr float kNavigationRepeatRate = 0.05F;

    explicit KeyState(bool systemRepeats) noexcept : repeatsFromSystem(systemRepeats) {}

    // Hears a key that went down, repeated or went up since the last frame.
    void handleKey(const KeyEvent& event) noexcept;

    // Starts a frame of `seconds`: the keys heard since the last frame become the presses of this one, and the navigation actions read from `navigation` as down unless `up` marks them, such as the actions that a layer above the UI holds.
    void beginFrame(float seconds, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& up) noexcept;

    // Lets go of every key, such as when the window loses the focus and never hears the keys go up.
    void clear() noexcept;

    [[nodiscard]] bool isDown(input::Key key) const noexcept;

    // Whether the key went down in this frame, or with `repeat` whether it went down or repeated.
    [[nodiscard]] bool isPressed(input::Key key, bool repeat = false) const noexcept;

    [[nodiscard]] const input::KeyModifiers& getModifiers() const noexcept {
        return modifiers;
    }

    [[nodiscard]] bool isDown(NavigationInput::Action action) const noexcept;
    [[nodiscard]] bool isPressed(NavigationInput::Action action, bool repeat = false) const noexcept;

    // Whether the person let go of the action in this frame, which an action that a layer above the UI took or that the lost focus ended never does, and how long it has been down, in seconds.
    [[nodiscard]] bool isReleased(NavigationInput::Action action) const noexcept;
    [[nodiscard]] float getHeldSeconds(NavigationInput::Action action) const noexcept;

  private:
    // How long something has been held down, and whether it went down, repeated or let go in the frame.
    struct Hold {
        bool down = false;
        bool pressed = false;
        bool repeated = false;
        bool released = false;
        float seconds = 0.0F;
    };

    [[nodiscard]] static std::size_t indexOf(input::Key key) noexcept;

    // Returns the key that holds an action down, or null while something else holds it.
    [[nodiscard]] const Hold* findKey(const NavigationInput& navigation, NavigationInput::Action action) const;

    // Whether a hold that lasted `before` seconds and lasts `after` now crossed a repeat at a delay and a rate.
    [[nodiscard]] static bool crossesRepeat(float before, float after, float delay, float rate) noexcept;

    bool repeatsFromSystem = true;
    input::KeyModifiers modifiers{};

    // The keys of the frame, and what the keys did since the last frame, which the next frame takes.
    std::array<Hold, input::Controls::kKeyCount> keys{};
    std::bitset<input::Controls::kKeyCount> heardDown;
    std::bitset<input::Controls::kKeyCount> heardPressed;
    std::bitset<input::Controls::kKeyCount> heardRepeated;
    std::array<Hold, NavigationInput::kActionCount> actions{};
};

} // namespace haylen::ui
