#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/layers/LayerStack.hpp"

namespace haylen::graphics {
class Viewport;
}

namespace haylen::ui {

// Hands the input of the player to the layers of the UI, from the top. The UI queues the platform events of a frame and the router handles them at the start of the next frame of the UI, in the order they arrived. A press, of a pointer, a key or an action, goes down the layers until one takes it, which keeps every later event of that press until it is released, while the layers above it that let it pass hear a cancel, and a press that no layer took belongs to the game, whose later events every layer hears without taking them. A pointer that hovers goes to the first layer that takes it, and the layer that had it before hears it leave when it no longer hears its moves. Text goes to the first layer that takes it. What no layer takes goes to the game, and the router answers whether the UI uses the pointer and the keyboard, which gameplay input then leaves alone.
class InputRouter final {
  public:
    explicit InputRouter(LayerStack& stack) noexcept : layers(stack) {}

    // Maps framebuffer pixels onto UI units through the viewport of the app, the point of design space at the top left of the UI and the design units one UI unit spans, which the UI sets at every frame it draws. Without a viewport, framebuffer pixels are design units.
    void setMapping(const graphics::Viewport* viewport, math::Vec2 origin, float scale) noexcept;

    // The real time of the UI that the events of the frame carry, in seconds.
    void setTime(double seconds) noexcept {
        time = seconds;
    }

    // Keeps an input of the player for `handleQueued`, and leaves out every other platform event.
    void queue(const platform::Event& event);
    [[nodiscard]] bool hasQueued() const noexcept {
        return !queued.empty() || queuedCancel.has_value();
    }

    // The pointers whose presses a cancel ends: every one, or the fingers and the pens on the screen alone.
    enum class Presses : std::uint8_t {
        All,
        OnScreen,
    };

    // Cancels the presses that a layer holds after the input queued before this call was handled, such as once the window lost the focus. What the pointers do until they lift belongs to the game, while a finger that landed on the UI still counts as the UI's.
    void queueCancel(Presses presses) noexcept;

    // Handles the queued input in the order it arrived. Every event reaches the layers even when a layer failed on an earlier one, and the first failure is thrown again once the last event was handled.
    void handleQueued();

    // Hands one platform event to the layers at once and returns whether a layer took it, which is the stage of the UI in the input order of the engine. An event that is no input of the player takes nothing.
    bool handle(const platform::Event& event);
    bool handle(const PointerEvent& event);
    bool handle(const KeyEvent& event);
    bool handle(const TextEvent& event);
    bool handle(const ActionEvent& event);

    // Hands the layers every action of the navigation that went down or up since the last call.
    void handleActions(const NavigationInput& navigation);

    // Whether an action went down and not up again, whoever holds it.
    [[nodiscard]] bool isActionDown(NavigationInput::Action action) const noexcept {
        return actionsDown[static_cast<std::size_t>(action)];
    }

    // The layer that holds an action that went down, or null while it is up or the game holds it.
    [[nodiscard]] const Layer* getActionHolder(NavigationInput::Action action) const noexcept;

    // Whether a layer covers a point in UI units with what it drew in the last frame, wherever the pointers are.
    [[nodiscard]] bool isCovering(math::Vec2 point) const;

    // Whether a layer uses the mouse: it holds its press or covers its last place, or keeps it by rules of its own.
    [[nodiscard]] bool isUsingPointer() const;

    // Whether a layer uses the wheel of the mouse, by the same terms.
    [[nodiscard]] bool isUsingWheel() const;

    // Whether a layer uses a finger: the layer that took the press of the finger answered that it landed on the UI, which counts until the next frame of input once the finger lifted, so the app that reads the finger as ended gets the same answer. Every other finger, such as one on a play area, is the game's.
    [[nodiscard]] bool isUsingPointer(std::uint64_t touchId) const;

    // Whether a layer uses the keyboard: it holds a key or keeps the keyboard by rules of its own.
    [[nodiscard]] bool isUsingKeyboard() const;

    // Forgets the queued input and every press and hover, such as when the UI stops.
    void reset() noexcept;

  private:
    // A pointer, key or action that went down, with the serial of the layer that took it, or 0 while the game holds it.
    // A finger keeps the answer of the layer that took it, whether it landed on the UI, until it lifts, and a pointer the last event that it sent, whose place a cancel repeats.
    struct PointerPress {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        input::MouseButton button = input::MouseButton::Left;
        std::uint64_t holder = 0;
        bool used = false;
        PointerEvent latest{};
    };

    struct KeyPress {
        input::Key key = input::Key::Unknown;
        std::uint64_t holder = 0;
    };

    // The cancel that waits among the queued input, before the event at its place.
    struct QueuedCancel {
        std::size_t place = 0;
        Presses presses = Presses::All;
    };

    // The layer that took the last move of a hovering pointer.
    struct Hover {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        std::uint64_t holder = 0;
    };

    [[nodiscard]] PointerEvent makePointer(const platform::Event& event, PointerEvent::Kind kind, PointerEvent::Device device, std::uint64_t id, math::Vec2 framebufferPoint) const;
    [[nodiscard]] PointerEvent makeTouch(const platform::Event& event, PointerEvent::Kind kind, const platform::TouchPoint& touch) const;
    [[nodiscard]] math::Vec2 toUi(math::Vec2 framebufferPoint) const noexcept;
    bool handleTouches(const platform::Event& event);
    void cancelPointers(Presses presses);

    static bool deliver(Layer& layer, const PointerEvent& event);
    static bool deliver(Layer& layer, const KeyEvent& event);
    static bool deliver(Layer& layer, const TextEvent& event);
    static bool deliver(Layer& layer, const ActionEvent& event);

    // Copies the layers whose owner lives from the top into storage that the next copy reuses, since a layer may add or remove layers while it handles an event.
    void snapshot();

    // Hands an event to a layer of the copy, unless a layer that heard the event before it took it out of the stack, whose plugin may have freed it. Returns whether the layer took the event.
    template <typename Event> bool hear(const LayerStack::Entry& entry, const Event& event) const;

    // Hands a press to the layers from the top until one takes it and gives the layers above it the cancel. Returns the serial of the layer that took it, or 0.
    template <typename Event> std::uint64_t routePress(const Event& event, const Event& cancel);

    // Hands a later event of a press to the layer that holds it, or to every layer while the game holds it. Returns whether a layer took it.
    template <typename Event> bool routeHeld(std::uint64_t holder, const Event& event);

    // Hands an event to the layers from the top until one takes it. Returns the serial of the layer that took it, or 0.
    template <typename Event> std::uint64_t routeLoose(const Event& event);

    // Hands an event to every layer, whose answers count for nothing.
    template <typename Event> void routeAll(const Event& event);

    // Remembers the layer that took a hovering pointer, and tells the layer that had it before and did not hear this event that the pointer left.
    void follow(const PointerEvent& event, std::uint64_t holder);
    [[nodiscard]] bool isHoldingMouse(const LayerStack::Entry& entry) const;
    [[nodiscard]] bool isAbove(std::uint64_t upper, std::uint64_t lower) const noexcept;
    [[nodiscard]] static bool isHovering(PointerEvent::Device device) noexcept {
        return device != PointerEvent::Device::Touch;
    }

    LayerStack& layers;
    const graphics::Viewport* viewport = nullptr;
    math::Vec2 origin{};
    float scale = 1.0F;
    double time = 0.0;
    std::vector<platform::Event> queued;
    std::vector<platform::Event> handling;
    std::optional<QueuedCancel> queuedCancel;
    std::vector<LayerStack::Entry> walking;
    std::vector<PointerPress> pointers;
    std::vector<PointerPress> liftedTouches;
    std::vector<KeyPress> keys;
    std::vector<Hover> hovers;
    std::array<std::uint64_t, NavigationInput::kActionCount> actionHolders{};
    std::array<bool, NavigationInput::kActionCount> actionsDown{};

    // The last place of the mouse in UI units and in framebuffer pixels, which a scroll and the use of the pointer read, or nothing once it left the window.
    std::optional<math::Vec2> mousePosition;
    math::Vec2 mouseFramebufferPosition{};
};

} // namespace haylen::ui
