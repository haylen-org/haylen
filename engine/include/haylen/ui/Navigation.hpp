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
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/ScopedConnection.hpp"

#include "haylen/ui/Message.hpp"
#include "haylen/ui/MessageStyles.hpp"
#include "haylen/ui/NavigationEffects.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyles.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/Router.hpp"
#include "haylen/ui/Transform.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Gui;
class NavigationStack;
class Screen;
class Ui;

// The navigation of the app: the stacks, tabs and splits that show screens in the areas of GUIs, the presentations over everything, among them the alerts and action sheets that the engine builds, and the messages above them all, the toasts, snackbars and banners that come and go on their own. A stack, tabs or a split lives until it closes, its owner ends or the GUI of its area unmounts, and a presentation until it is dismissed. Screens may hold areas of their own, so a stack can live in a screen of another stack, such as a split inside a tab. The system back goes through the layers from the top, the presentations and then the app under them. In each layer it pops the innermost stack that shows and can pop, then goes to the first tab, and then a modal presentation is dismissed and keeps the back from the layers under it, while a sheet that is not modal goes down to its lowest detent. Only then does the back reach the app.
class Navigation final {
  public:
    Navigation(core::Engine& engine, Ui& ui);
    ~Navigation();

    Navigation(const Navigation&) = delete;
    Navigation& operator=(const Navigation&) = delete;

    // An alert or an action sheet that the navigation builds and presents: a title, a message and the actions the person chooses from. An alert interrupts with a decision in a dialog, such as a confirmation before something is deleted. An action sheet offers the choices of one control, such as the ways to share a picture, next to that control on a wide screen and from the bottom of a compact one. The cancel action leads and lets the person dismiss the alert, a destructive action shows in the danger color, and the last default action is the preferred one.
    struct Alert {
        enum class Style : std::uint8_t {
            Alert,
            ActionSheet,
        };

        enum class Role : std::uint8_t {
            Default,
            Cancel,
            Destructive,
        };

        struct Action {
            std::string id;

            // The label of the action, a text value of the UI such as a string or a localized key.
            core::Json text{};
            Role role = Role::Default;
        };

        // The width of an action sheet that points at its anchor, in UI units.
        static constexpr float kActionSheetWidth = 520.0F;

        // The cancel action, which the person also chooses by dismissing the alert, or null for an alert that only its actions close.
        [[nodiscard]] const Action* findCancel() const noexcept;

        Style style = Style::Alert;
        core::Json title{};
        core::Json message{};
        std::vector<Action> actions{};

        // The node that an action sheet points at on a wide screen.
        std::optional<Region> anchor{};
    };

    // The area of a node of a mounted GUI that a stack fills, and its first screen, or none for an empty stack.
    struct StackOptions {
        Region region;
        std::shared_ptr<Screen> root{};
    };

    // The area of a node of a mounted GUI that the tabs fill, the tabs and the id of the one that shows first.
    struct TabsOptions {
        Region region;
        std::vector<NavigationTabs::Tab> tabs{};
        std::string selected{};
    };

    // The areas of the list and of its detail, the first screen of the list, what makes the screen that the detail shows while the person chose nothing, and whether the split shows as one stack.
    struct SplitOptions {
        Region primary;
        Region detail;
        std::shared_ptr<Screen> root{};
        NavigationSplit::Factory placeholder{};
        bool collapsed = false;
    };

    // Creates a stack, tabs or a split in the area of nodes of a mounted GUI. Throws `std::invalid_argument` for a GUI that is not mounted or that has no node with the id.
    [[nodiscard]] std::shared_ptr<NavigationStack> createStack(StackOptions options);
    [[nodiscard]] std::shared_ptr<NavigationTabs> createTabs(TabsOptions options);
    [[nodiscard]] std::shared_ptr<NavigationSplit> createSplit(SplitOptions options);

    // Presents a screen over everything the app shows.
    [[nodiscard]] std::shared_ptr<Presentation> present(std::shared_ptr<Screen> screen, Presentation::Options options);

    // Creates the routes of the app, which open the links that `linkOpened` reports and build the state they name, and which build again the state that the last run kept when they keep it. Throws `std::invalid_argument` for the routes that `Router` refuses.
    [[nodiscard]] std::shared_ptr<Router> createRouter(Router::Options options);

    // Returns the split whose list lies in the GUI of a screen, such as the conversations inside the screen of a tab, or nothing.
    [[nodiscard]] std::shared_ptr<NavigationSplit> findSplit(const Screen& host) const;

    // Presents an alert or an action sheet that the engine builds, whose result is the id of the action the person chose. Throws `std::invalid_argument` for no actions, an action without an id, a repeated id and more than one cancel action.
    [[nodiscard]] std::shared_ptr<Presentation> presentAlert(Alert alert);

    // The presentations that show or leave, from the bottom up.
    [[nodiscard]] const std::vector<std::shared_ptr<Presentation>>& getPresentations() const noexcept {
        return presentations;
    }

    // Shows a toast, a snackbar or a banner over everything the app shows, or puts it in the queue of its stack. Throws `std::invalid_argument` for an unknown property, a wrong value and a message without a title or a text.
    [[nodiscard]] std::shared_ptr<Message> showMessage(const core::Json& properties);

    // The messages that wait, show or leave, in the order they asked to show.
    [[nodiscard]] const std::vector<std::shared_ptr<Message>>& getMessages() const noexcept {
        return messages;
    }

    // Keeps the messages inside the area of a node, such as the middle that the bars of an app leave between them, so a snackbar never covers a tab bar, while the node draws and no modal presentation covers it, and in the safe area otherwise or without an area. The area ends when its GUI unmounts. Throws `std::invalid_argument` for a GUI that is not mounted or a node that the GUI lacks.
    void setMessageArea(std::optional<Region> value);
    [[nodiscard]] const std::optional<Region>& getMessageArea() const noexcept {
        return messageArea;
    }

    // Whether the system back goes back somewhere in the app: a stack that pops, tabs that go to the first tab or a presentation that leaves.
    [[nodiscard]] bool canGoBack() const;

    // Takes the system back and returns whether it went back somewhere. The screen that a pop or a dismissal would take away hears it first and may keep its place.
    bool goBack();

    // Whether a finger that drags from the edge where the interface starts goes back in the stacks that do not choose for themselves, such as those of tabs, or nothing to do so where the screens of the system do, on iPhones and iPads.
    void setEdgeBack(std::optional<bool> value) noexcept {
        edgeBack = value;
    }
    [[nodiscard]] const std::optional<bool>& getEdgeBack() const noexcept {
        return edgeBack;
    }

    // The effects that the transitions of the navigation name, the built-in ones and those that the app and its plugins add.
    [[nodiscard]] NavigationEffects& getEffects() noexcept {
        return effects;
    }

    // The styles that presentations name, the built-in ones and those that the app and its plugins add.
    [[nodiscard]] PresentationStyles& getPresentationStyles() noexcept {
        return presentationStyles;
    }

    // The styles that messages name, the built-in ones and those that the app and its plugins add.
    [[nodiscard]] MessageStyles& getMessageStyles() noexcept {
        return messageStyles;
    }

    // The longest that a change waits for the GUI of the screen it shows to lay out with every picture, in seconds, after which it plays and a late picture shows when it arrives.
    static constexpr float kReadyWait = 0.5F;

    // How long the screen that a back brought shows before another press of the back goes on from it, in seconds. A button that bounces presses again within a few hundredths of a second, before the person saw where the first press led, and nobody presses twice on purpose that fast.
    static constexpr float kBackShownTime = 0.1F;

    // The section of the resume store of `haylen.storage.ResumeStore` where a router that restores keeps the locations of the navigation.
    static constexpr std::string_view kResumeSection = "navigation";

  private:
    friend class EdgeBackView;
    friend class GuiHost;
    friend class Ui;
    friend class NavigationStack;
    friend class NavigationTabs;
    friend class NavigationSplit;
    friend class Presentation;
    friend class PresentationView;
    friend class Router;

    // How a screen draws in a frame. A screen that moves lays out in its area as the effect of its transition poses it at its distance from its place, and an inert screen takes no input and no focus. The effect lives as long as the change or the presentation that holds it, which outlives the frame.
    struct Look {
        bool shown = false;
        bool inert = false;
        const NavigationEffect* effect = nullptr;
        float distance = 0.0F;

        // The side the screen moves toward, 1 for the end of the reading direction and -1 for its start, and whether it is the screen above the other.
        float side = 1.0F;
        bool above = true;
        bool reducedMotion = false;

        // The transform of the screen, whose offset across the reading direction spans the width given, mirrored in a right to left interface, and whose offset down spans the room below.
        [[nodiscard]] Transform pose(float width, float below, bool rightToLeft) const;
    };

    [[nodiscard]] Look getLook(const Screen& screen) const;

    // Moves the transitions on, runs the update hook of the screens that draw and tells the app what its messages did.
    void update(float deltaSeconds);

    // Whether a transition plays, a presentation moves, the screen of a back waits to be seen or the app has still to hear what its messages did, which the next frames move on.
    [[nodiscard]] bool isAnimating() const;

    // Goes back for a press of the person, whose screen then has to show before the next press goes on from it.
    void goBackByPress();

    // Whether the screen that the last press of the back brought has not shown long enough for the person to see it, so a press now stays with the navigation and changes nothing.
    [[nodiscard]] bool isShowingBack() const noexcept {
        return backShown.has_value();
    }

    // Counts the time that the screen of the last press shows, from the frame that starts to draw it.
    void followBack(float deltaSeconds);

    // Tells the app that its messages came on screen, that the person tapped them or pressed their actions, and that they left, and lets a snackbar or a banner that waits replace the one of its style and position that shows with a lower priority.
    void updateMessages();
    void followLaunchLink();

    // Opens the links that waited for a screen that left.
    void followWaitingLinks();

    // Adds a screen that leaves and, before it, the screens of the stacks in its GUI, which leave with it, from the top down.
    void collectLeaving(const std::shared_ptr<Screen>& screen, std::vector<std::shared_ptr<Screen>>& found) const;

    // Builds again the state of the navigation that the run before kept, through a router that keeps it.
    void restoreState(Router& router);
    void replaceMessages();

    // Runs the render hook of the screens that draw.
    void render();

    // Closes the stacks, tabs and splits whose area lies in the GUI, which unmounts.
    void closeHostedBy(const Gui& gui);

    // Ends everything at once, as the UI stops.
    void closeAll();

    // Whether the stack goes back from its edge: by its own choice, by the one of the navigation, or as the system does.
    [[nodiscard]] bool hasEdgeBack(const NavigationStack& stack) const;

    // Whether the system asks for reduced motion now.
    [[nodiscard]] bool isMotionReduced() const;

    // Runs a hook of a screen and reports its failure to the error screen as a failure of the lifecycle.
    template <typename Hook> void notify(Screen& screen, Hook&& hook);

    // Tells the event bus that a screen appeared or disappeared, before the hook of the screen, which may show another one.
    void tellShown(Screen& screen, bool shown);
    [[nodiscard]] bool askBack(Screen& screen);

    // Whether the GUI of a screen laid out in an earlier frame with every picture it shows, or the screen has no GUI to wait for.
    [[nodiscard]] bool isReady(const Screen& screen) const;

    // A screen joins a stack or a presentation, or moves to another stack.
    void place(Screen& screen, const std::shared_ptr<NavigationStack>& stack);
    void place(Screen& screen, const std::shared_ptr<Presentation>& presentation);

    // The steps of a screen that shows and leaves. A screen that starts to show builds and mounts its GUI the first time, and the top screens of the stacks in its GUI show and leave with it.
    void beginAppear(Screen& screen);
    void endAppear(Screen& screen);
    void beginDisappear(Screen& screen);
    void endDisappear(Screen& screen);
    void showAtOnce(Screen& screen);
    void hideAtOnce(Screen& screen);
    void removeScreen(Screen& screen);

    void mountScreen(Screen& screen);
    void unmountScreen(Screen& screen);
    void checkRegion(const Region& region) const;
    void showHosted(const Screen& screen, bool value);

    // Whether the screen whose GUI holds the area of a stack shows, which a stack in a GUI of no screen always finds.
    [[nodiscard]] bool isHostShowing(const NavigationStack& stack) const;

    // Whether the top screen of a stack draws: the stack shows and its area lies in a GUI that shows, or in a screen that draws.
    [[nodiscard]] bool isDrawn(const NavigationStack& stack) const;
    [[nodiscard]] bool isDrawn(const Screen& screen) const;

    // The screen whose GUI a stack lies in, or null for a stack in a GUI of no screen.
    [[nodiscard]] const Screen* findHostScreen(const NavigationStack& stack) const;
    [[nodiscard]] std::size_t getDepth(const NavigationStack& stack) const;

    // The presentation a stack lies in through the screens that hold its area, or null for a stack under every presentation.
    [[nodiscard]] const Presentation* findPresentation(const NavigationStack& stack) const;

    // The topmost modal presentation that has not left, which takes the input of everything under it.
    [[nodiscard]] const Presentation* getTopModal() const;

    // Collects the stacks of a layer, a presentation or the app under every presentation, that draw, the innermost first.
    void collectActive(const Presentation* layer, std::vector<NavigationStack*>& found) const;

    // Whether the system back goes back in the stacks and tabs of a layer, and goes back there.
    [[nodiscard]] bool canGoBackIn(const Presentation* layer) const;
    [[nodiscard]] bool goBackIn(const Presentation* layer);
    void collectDrawn(std::vector<std::shared_ptr<Screen>>& found) const;

    void forget(const NavigationStack& stack);
    void forget(const NavigationTabs& closed);
    void forget(const NavigationSplit& split);
    void forget(const Presentation& presentation);
    void forget(const Message& message);
    void forget(const Router& router);

    core::Engine& engine;
    Ui& ui;
    NavigationEffects effects;
    PresentationStyles presentationStyles;
    MessageStyles messageStyles;
    std::vector<std::shared_ptr<NavigationStack>> stacks;
    std::vector<std::shared_ptr<NavigationTabs>> tabs;
    std::vector<std::shared_ptr<NavigationSplit>> splits;
    std::vector<std::shared_ptr<Presentation>> presentations;
    std::vector<std::shared_ptr<Message>> messages;
    std::optional<Region> messageArea;
    std::optional<bool> edgeBack;
    std::vector<std::shared_ptr<Router>> routers;

    // The last link that opened the app before it created a router that opens links, such as the link that launched it while its first scene loads, which that router opens in its first update.
    std::optional<std::string> launchLink;
    core::ScopedConnection linkConnection;
    core::EventsClient events;
    std::uint32_t appearedType = 0;
    std::uint32_t disappearedType = 0;
    bool routed = false;

    // How long the screen that the last press of the back brought has shown, negative until the frame that starts to draw it, or none once the person saw it.
    std::optional<float> backShown;

    // The containers and screens that an update or a render walks, kept between frames so they allocate nothing.
    std::vector<std::shared_ptr<NavigationStack>> walkedStacks;
    std::vector<std::shared_ptr<Presentation>> walkedPresentations;
    std::vector<std::shared_ptr<Message>> walkedMessages;
    std::vector<std::shared_ptr<Screen>> walkedScreens;
    mutable std::vector<NavigationStack*> activeStacks;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Navigation::Alert::Style> : EnumTable<haylen::ui::Navigation::Alert::Style> {
    static constexpr std::array<Entry, 2> kNames{{{"alert", Value::Alert}, {"actionSheet", Value::ActionSheet}}};
};

template <> struct EnumNames<haylen::ui::Navigation::Alert::Role> : EnumTable<haylen::ui::Navigation::Alert::Role> {
    static constexpr std::array<Entry, 3> kNames{{{"default", Value::Default}, {"cancel", Value::Cancel}, {"destructive", Value::Destructive}}};
};

} // namespace haylen::core
