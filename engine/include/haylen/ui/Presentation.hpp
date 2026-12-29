#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/NavigationEffects.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/PresentationStyles.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/input/PointerRegion.hpp"

namespace haylen::ui {

class Navigation;
class PresentationView;
class Screen;
class Ui;

// A screen presented over what the app shows, which starts a flow of its own, such as a new post, a checkout or a picker. A modal presentation takes the input and the focus of everything under it until it leaves, and a sheet that is not modal leaves them to the app, such as the queue of a player that stays open while the person browses. The presented flow may return a value to whoever presented it, which the presentation keeps as its result once it leaves. A sheet rises from the bottom on a surface of the theme panel color. On a compact screen it fills the width and rests at one of its detents, such as half the screen or nearly all of it, which a drag on its grabber or its empty surface moves between, and a drag below its lowest detent dismisses it. On a wide screen a form sheet floats as a card in the middle and a page sheet rests at its detents along the bottom with a bounded width. A full screen presentation covers the whole screen, a dialog fades in over the dimmed screen and draws its own card, a drawer slides in from the start edge, and a popover floats next to the control it points at with an arrow, or becomes a sheet on a compact screen. These are the built-in styles of `PresentationStyles`, which the app and its plugins add to.
class Presentation final : public std::enable_shared_from_this<Presentation> {
  public:
    // The names of the built-in styles.
    static constexpr std::string_view kSheet = "sheet";
    static constexpr std::string_view kFullScreen = "fullScreen";
    static constexpr std::string_view kDialog = "dialog";
    static constexpr std::string_view kDrawer = "drawer";
    static constexpr std::string_view kPopover = "popover";

    // Why a presentation left: the app dismissed it, the person dismissed it, a link replaced what the person was doing, or its owner ended or its style left.
    enum class Reason : std::uint8_t {
        Dismissed,
        Person,
        Replaced,
        Owner,
    };

    // How a sheet shows on a wide screen: a card in the middle, or a page that rests at its detents along the bottom.
    enum class Size : std::uint8_t {
        Form,
        Page,
    };

    // A height a sheet rests at on a compact screen and a page sheet on a wide one: about half the screen, nearly all of it, the height its screen measures, or a height in UI units above the bottom of the safe area.
    struct Detent {
        enum class Kind : std::uint8_t {
            Medium,
            Large,
            Fit,
            Height,
        };

        Kind kind = Kind::Large;
        float height = 0.0F;
    };

    // The widest and tallest form sheet of a wide screen, the widest page sheet, the room a sheet keeps from the edges of the safe area and above it on a compact screen, the width of a popover and a drawer, and the size of the arrow of a popover, in UI units.
    static constexpr float kSheetWidth = 760.0F;
    static constexpr float kSheetHeight = 1000.0F;
    static constexpr float kPageWidth = 1040.0F;
    static constexpr float kSheetMargin = 32.0F;
    static constexpr float kSheetTop = 24.0F;
    static constexpr float kPopoverWidth = 480.0F;
    static constexpr float kDrawerWidth = 560.0F;
    static constexpr float kArrowSize = 20.0F;
    static constexpr float kDialogDuration = 0.2F;

    // The band along the top of a sheet that holds its grabber, and the size of the grabber, in UI units.
    static constexpr float kGrabberBand = 36.0F;
    static constexpr math::Vec2 kGrabberSize{72.0F, 10.0F};

    // How much the GUIs behind a page sheet at its largest detent shrink on a compact screen, so the sheet reads as a card over them, and how far a sheet stretches past its highest detent compared with the finger.
    static constexpr float kBehindScale = 0.92F;
    static constexpr float kStretch = 0.3F;

    struct Options {
        // The name of a style of `PresentationStyles`.
        std::string style{kSheet};

        // The transition of the presentation and of its dismissal, or the transition of its style when empty: a rise for a sheet and a full screen presentation, a slide for a drawer and a fade of `kDialogDuration` for a dialog and a popover.
        std::optional<NavigationTransition> transition{};

        // Whether the person dismisses it with a tap on the backdrop, a drag, Escape or the system back.
        bool dismissible = true;

        // Whether it takes the input and the focus of everything under it, which only a style that allows it, such as a sheet, may give up.
        bool modal = true;

        // The color of the surface in place of the theme color, such as a dark stage behind pictures.
        std::optional<math::Color> color{};

        // The radius in UI units that blurs what lies behind the surface, and how much of the color of the surface covers it, from 0 to 1, in place of the theme metrics `overlayBlur` and `overlayOpacity`. A surface that covers everything draws no blur. While the system asks for reduced transparency, the surface covers what lies behind it as it does without them.
        std::optional<float> blur{};
        std::optional<float> opacity{};

        // The widest and tallest form sheet of a wide screen, in UI units.
        float maxWidth = kSheetWidth;
        float maxHeight = kSheetHeight;
        Size size = Size::Form;

        // The detents of a sheet from the lowest to the highest, and the one it opens at.
        std::vector<Detent> detents{Detent{}};
        std::size_t detent = 0;

        // Whether a sheet shows its grabber, which it does by default while it has more than one detent.
        std::optional<bool> grabber{};

        // Whether content of the screen that scrolls down passes the finger on to a sheet: a finger that moves up raises the sheet to its highest detent before the content scrolls, and one that moves down lowers and dismisses it once the content shows its start.
        bool contentDrags = true;

        // The width of a popover and of a drawer, in UI units.
        std::optional<float> width{};

        // The node that a popover points at.
        std::optional<Region> anchor{};
    };

    // Navigation creates presentations, which register with it. Throws `std::invalid_argument` for a missing screen, a screen that a stack or another presentation holds, a size that is not positive, a blur below 0, an opacity outside 0 to 1, no detents, a detent out of the list, a style that no one added, a presentation that is not modal in a style that takes the input of the app, and a presentation without an anchor in a style that points at one.
    Presentation(Navigation& owner, std::shared_ptr<Screen> presented, Options settings);
    ~Presentation();

    Presentation(const Presentation&) = delete;
    Presentation& operator=(const Presentation&) = delete;

    // Plays the transition back and removes the screen once the presentation left, with the result that whoever presented it receives. A presentation that is still arriving goes back from where it shows, and one that leaves already stays as it is.
    void dismiss(core::Json value = nullptr, const std::optional<NavigationTransition>& transition = std::nullopt);

    // Moves a sheet to one of its detents with a glide, and throws `std::invalid_argument` for an index out of its list.
    void setDetent(std::size_t index);
    [[nodiscard]] std::size_t getDetent() const noexcept {
        return detent;
    }

    [[nodiscard]] const std::shared_ptr<Screen>& getScreen() const noexcept {
        return screen;
    }
    // The name of the style the presentation was presented with.
    [[nodiscard]] const std::string& getStyle() const noexcept {
        return options.style;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] bool isDismissible() const noexcept {
        return options.dismissible;
    }
    [[nodiscard]] bool isModal() const noexcept {
        return options.modal;
    }

    // Whether the sheet shows its grabber, which it does by default while it has more than one detent.
    [[nodiscard]] bool hasGrabber() const noexcept {
        return options.grabber.value_or(options.detents.size() > 1);
    }

    // Whether the presentation leaves or left already.
    [[nodiscard]] bool isDismissed() const noexcept {
        return phase == Phase::Leaving || phase == Phase::Gone;
    }

    // The value the presentation was dismissed with, null until then and when the person dismissed it.
    [[nodiscard]] const core::Json& getResult() const noexcept {
        return result;
    }

    // Why the presentation leaves, nothing until it starts to.
    [[nodiscard]] const std::optional<Reason>& getReason() const noexcept {
        return reason;
    }

    // Returns the width of the area the screen lays out in, which the height its screen measures at that width follows.
    [[nodiscard]] float getAreaWidth(const PresentationStyle::Frame& frame) const;

    // Returns where the screen lays out and the surface draws, which its style, or the style it becomes on the frame, lays out at the detent the presentation rests at, moved by a drag or a glide. A presentation whose style left lays out nothing until it leaves in the next update.
    [[nodiscard]] PresentationStyle::Layout getLayout(const PresentationStyle::Frame& frame) const;

    // Tells that a sheet rests at another detent, after a drag or `setDetent`.
    core::Signal<Presentation&> detentChanged;

    // Tells that the presentation left the screen and its screen was removed, once its result is known.
    core::Signal<Presentation&> dismissed;

  private:
    friend class AlertScreen;
    friend class Navigation;
    friend class NavigationLink;
    friend class PresentationView;
    friend class Router;
    friend class Ui;

    enum class Phase : std::uint8_t {
        Arriving,
        Shown,
        Leaving,
        Gone,
    };

    // The rate of the spring that glides a surface to its resting place, per second, which goes on with the speed of the drag and stops without swinging, and the distance under which it rests, in UI units.
    static constexpr float kGlideRate = 20.0F;
    static constexpr float kRestDistance = 0.1F;

    // The speed of a drag that flings the surface away whatever its distance, in points of the screen per second, and how far ahead of where a sheet is its speed carries it, in seconds.
    static constexpr float kFlingSpeed = 700.0F;
    static constexpr float kCarrySeconds = 0.2F;

    // Whether a width or a height is a finite size above 0.
    [[nodiscard]] static bool isMeasured(float value) noexcept;

    // Opens the presentation: its screen joins, builds its GUI and appears.
    void open();
    void advance(float deltaSeconds);

    // Whether the presentation arrives, leaves or glides toward its place, which its next frames move.
    [[nodiscard]] bool isMoving() const noexcept;
    void finishArriving();
    void finishLeaving();

    // How far the presentation is from showing whole, from 1 before it arrives to 0 once it shows.
    [[nodiscard]] float getDistance() const;

    // Whether the presentation rests at a detent above its lowest one, where the system back moves it down, which a card that has no detents never does.
    [[nodiscard]] bool canLowerDetent() const;

    // The top of the surface of a sheet resting at a detent.
    [[nodiscard]] float getDetentTop(const PresentationStyle::Frame& frame, std::size_t index) const;

    // Adds to a frame what the style reads of the presentation: whether the screen is compact, the move of a drag or a glide and the tops of the detents.
    [[nodiscard]] PresentationStyle::Frame complete(const PresentationStyle::Frame& frame) const;

    // The style that lays the presentation out on a frame: its own, or the style it becomes on that frame.
    [[nodiscard]] const PresentationStyle& getShownStyle(const PresentationStyle::Frame& frame) const;

    // The person drags the surface by a distance toward where it closes, and lets go of it at a speed in UI units per second, which rests a sheet at the detent nearest to where it is heading or dismisses the presentation past its lowest detent.
    void drag(float distance);
    void release(float velocity);

    // Moves a surface that nobody drags toward its resting place.
    void glide(float seconds);

    // How far a sheet or a card lies below the place it rests highest at, in UI units, or nothing for a presentation that the content of its screen does not drag.
    [[nodiscard]] std::optional<float> getRoomAbove() const;

    // Asks the screen whether the person may take it away, and dismisses the presentation when it may, returning whether it did.
    [[nodiscard]] bool dismissByPerson();

    // Plays the transition back and removes the screen for a reason, with the result that whoever presented it receives.
    void leave(Reason why, core::Json value, const std::optional<NavigationTransition>& leaving);

    Navigation& navigation;
    std::shared_ptr<Screen> screen;
    Options options;
    PresentationStyles::Played style;
    NavigationTransition transition;
    NavigationEffects::Played effect;
    Phase phase = Phase::Arriving;
    float elapsed = 0.0F;

    // How far from showing whole the presentation was as it started to leave, which is 0 unless it was still arriving.
    float departure = 0.0F;
    core::Json result;
    std::optional<Reason> reason;
    std::size_t detent = 0;

    // The detent that the sheet last told it rests at.
    std::size_t restedDetent = 0;

    // How far the surface lies from its resting place toward where it closes, which a drag sets and a glide brings back to zero, and the speed of the glide.
    float offset = 0.0F;
    float speed = 0.0F;
    float dragStart = 0.0F;
    bool dragging = false;

    // The areas of the chrome that hear the pointer: the backdrop of a modal presentation, whose press dismisses it, the surface that a drag moves and the grabber, which a tap cycles through the detents and a drag moves.
    std::shared_ptr<PointerRegion> backdropRegion = std::make_shared<PointerRegion>();
    std::shared_ptr<PointerRegion> surfaceRegion = std::make_shared<PointerRegion>();
    std::shared_ptr<PointerRegion> grabberRegion = std::make_shared<PointerRegion>();

    // What the presentation laid out against when it last drew, which a glide between detents and the end of a drag measure from.
    std::optional<PresentationStyle::Frame> lastFrame;

    // How long the presentation waited for its screen to lay out with every picture it shows before it started to arrive, and whether the move that brings it in or takes it away started.
    float waited = 0.0F;
    bool moving = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Presentation::Reason> : EnumTable<haylen::ui::Presentation::Reason> {
    static constexpr std::array<Entry, 4> kNames{{{"dismissed", Value::Dismissed}, {"person", Value::Person}, {"replaced", Value::Replaced}, {"owner", Value::Owner}}};
};

template <> struct EnumNames<haylen::ui::Presentation::Size> : EnumTable<haylen::ui::Presentation::Size> {
    static constexpr std::array<Entry, 2> kNames{{{"form", Value::Form}, {"page", Value::Page}}};
};

template <> struct EnumNames<haylen::ui::Presentation::Detent::Kind> : EnumTable<haylen::ui::Presentation::Detent::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"medium", Value::Medium}, {"large", Value::Large}, {"fit", Value::Fit}, {"height", Value::Height}}};
};

} // namespace haylen::core
