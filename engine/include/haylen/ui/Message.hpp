#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/ui/input/PointerRegion.hpp"

namespace haylen::ui {

class MessageStyles;
class MessageView;
class Navigation;
class NavigationLink;

// A short message over everything the app shows, which tells of something that happened and goes away on its own. Its style says how it behaves: a toast confirms something in a pill at the bottom middle that fits its text, a snackbar tells of an action across the bottom with a button that acts on it, such as an undo after a deletion, a banner drops in under the status bar at the top, such as a new chat message, with a picture at its start, and the app and its plugins add styles of their own to `MessageStyles`. The messages of one position stack without covering each other, as a list or as a deck. A few toasts show at once and one snackbar or banner at a time, while the others wait their turn, a higher priority before a lower one. A snackbar or a banner of a higher priority than the one of its style that shows replaces it. A message stays for its duration while nothing holds its stack, and leaves when its time ends, when the person taps it, closes it, swipes it away or presses its action, or when the app dismisses it. Screen readers hear every message that comes on screen.
class Message final : public std::enable_shared_from_this<Message> {
  public:
    enum class Priority : std::uint8_t {
        Low,
        Normal,
        High,
    };

    // Why a message left: its time ended, the person tapped it, closed it, swiped it away or pressed its action, the app dismissed it, a message of its style with a higher priority took its place, or its owner ended.
    enum class Reason : std::uint8_t {
        Timeout,
        Tapped,
        Closed,
        Swiped,
        Action,
        Dismissed,
        Replaced,
        Owner,
    };

    // What the message says and how it looks, which the UI defines in its own header.
    struct Content;

    // The properties that change what a message says and how it looks, which `update` takes, and those that only a new message takes.
    static constexpr std::array<std::string_view, 10> kContentKeys{"title", "text", "icon", "action", "tone", "variant", "indicator", "progress", "closable", "duration"};
    static constexpr std::array<std::string_view, 5> kPlacementKeys{"style", "priority", "position", "arrangement", "expandable"};

    // The names of the built-in styles.
    static constexpr std::string_view kToast = "toast";
    static constexpr std::string_view kSnackbar = "snackbar";
    static constexpr std::string_view kBanner = "banner";

    // Navigation creates messages from their properties, with the style that their `style` names. Throws `std::invalid_argument` for an unknown property, a wrong value, a style that no one added and a message without a title or a text.
    Message(const core::Json& properties, MessageStyles& styles);
    ~Message();

    Message(const Message&) = delete;
    Message& operator=(const Message&) = delete;

    // Changes what the message says and how it looks with the properties of its content, and a `duration` starts its time again. Throws `std::invalid_argument` like the constructor, and for the properties that only the constructor takes.
    void update(const core::Json& properties);

    // Lets the message go with the reason `dismissed`: a message that shows leaves the screen, and one that waits leaves the queue. A message that leaves already stays as it is.
    void dismiss();

    [[nodiscard]] const std::string& getStyle() const noexcept {
        return style;
    }
    [[nodiscard]] Priority getPriority() const noexcept {
        return priority;
    }

    // Whether the message came on screen, which it keeps once it left.
    [[nodiscard]] bool isShown() const noexcept {
        return shownOnce;
    }

    // Whether the message leaves or left already.
    [[nodiscard]] bool isDismissed() const noexcept {
        return phase == Phase::Leaving || phase == Phase::Gone;
    }

    // Why the message leaves, nothing until it starts to.
    [[nodiscard]] const std::optional<Reason>& getReason() const noexcept {
        return reason;
    }

    // Tells that the message came on screen, that the person pressed its action, that the person tapped it, and that it left the screen once its reason is known.
    core::Signal<Message&> appeared;
    core::Signal<Message&> actionPressed;
    core::Signal<Message&> tapped;
    core::Signal<Message&> dismissed;

  private:
    friend class Navigation;
    friend class MessageView;
    friend class NavigationLink;

    enum class Phase : std::uint8_t {
        Waiting,
        Shown,
        Leaving,
        Gone,
    };

    // Throws for a key that a message does not know, or that only a new message takes while `creating` is not set.
    static void checkKeys(const core::Json& properties, bool creating);
    static void checkText(const Content& checked);

    // Starts to leave the screen for a reason, or leaves the queue at once when the message never showed.
    void leave(Reason why);

    // Leaves at once wherever it is, as its owner ends.
    void vanish();

    // The time a message stays: its own duration, or the one of its style.
    [[nodiscard]] float getDuration() const noexcept;

    // The name of the style, and its hash, which the stacks compare.
    std::string style{kToast};
    std::uint64_t styleKey = 0;
    Priority priority = Priority::Normal;
    std::unique_ptr<Content> content;
    Phase phase = Phase::Waiting;
    std::optional<Reason> reason;
    bool shownOnce = false;

    // What the next update tells the app: that the message came on screen and why it started to leave.
    bool appearReported = false;
    bool leaveReported = false;

    // The key of the message in the stacks, when it asked to show and, once it shows, when it came on screen, how long it stayed, and the time of the UI that it last counted with whether its stack was held then.
    std::uint64_t key = 0;
    double since = -1.0;
    float elapsed = 0.0F;
    double counted = 0.0;
    bool countedHeld = false;

    // How far it came in, its distance from the edge of its stack, how many messages of a closed deck lie in front of it, and how far a swipe moved it.
    float appear = 0.0F;

    // The message came on screen or started to leave since its last step, so the time of the frame that did so does not count and its move shows from its start.
    bool fresh = false;
    float offset = 0.0F;
    float depth = 0.0F;
    float swipe = 0.0F;
    bool swiping = false;

    // The areas of the message that hear the pointer: the body that a tap or a swipe takes, and the action and the close button over it.
    std::shared_ptr<PointerRegion> bodyRegion = std::make_shared<PointerRegion>();
    std::shared_ptr<PointerRegion> actionRegion = std::make_shared<PointerRegion>();
    std::shared_ptr<PointerRegion> closeRegion = std::make_shared<PointerRegion>();
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Message::Priority> : EnumTable<haylen::ui::Message::Priority> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"normal", Value::Normal}, {"high", Value::High}}};
};

template <> struct EnumNames<haylen::ui::Message::Reason> : EnumTable<haylen::ui::Message::Reason> {
    static constexpr std::array<Entry, 8> kNames{{{"timeout", Value::Timeout}, {"tapped", Value::Tapped}, {"closed", Value::Closed}, {"swiped", Value::Swiped}, {"action", Value::Action}, {"dismissed", Value::Dismissed}, {"replaced", Value::Replaced}, {"owner", Value::Owner}}};
};

} // namespace haylen::core
