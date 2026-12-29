#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/core/Signal.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/NavigationEffects.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/input/PointerRegion.hpp"

namespace haylen::ui {

class Navigation;
class Screen;

// Screens on top of each other in the area of a node of a GUI, such as the middle of an app between its bars, where only the top screen shows. Every change of the stack is a new list of screens: a push adds a screen on top, a pop takes the top away, and a deep link sets the whole list. The screen that leaves and the screen that comes play the transition of the change inside the area while the GUI around them stays, and they take no input until it ends. A change while another one plays finishes the other at once. Where the system does so, a finger that drags from the edge where the interface starts takes the top screen back with it, as the screens of the system go back. A hidden stack, such as the stack of a tab that does not show, keeps its screens with their state, and a closed stack removes them all.
class NavigationStack final : public std::enable_shared_from_this<NavigationStack> {
  public:
    // Navigation creates stacks, which register with it.
    NavigationStack(Navigation& owner, Region region);
    ~NavigationStack();

    NavigationStack(const NavigationStack&) = delete;
    NavigationStack& operator=(const NavigationStack&) = delete;

    // Throws `std::invalid_argument` for a screen that another stack or a presentation holds, or one that the list holds twice, and `std::logic_error` once the stack closed.
    void push(std::shared_ptr<Screen> screen, const NavigationTransition& transition = {});
    void pop(const NavigationTransition& transition = {});

    // Pops the screens above a screen of the stack, and throws `std::invalid_argument` for a screen that the stack does not hold.
    void popTo(const Screen& screen, const NavigationTransition& transition = {});
    void popToRoot(const NavigationTransition& transition = {});

    // Puts a screen in the place of the top screen.
    void replace(std::shared_ptr<Screen> screen, const NavigationTransition& transition = {});

    // Makes the list of screens, from the root to the top, as a deep link does. The change goes back when the new top screen was below the old one, and forward otherwise.
    void replaceAll(std::vector<std::shared_ptr<Screen>> next, const NavigationTransition& transition = {});

    // Removes every screen at once, and the stack takes no changes anymore.
    void close();

    [[nodiscard]] const std::vector<std::shared_ptr<Screen>>& getScreens() const noexcept {
        return screens;
    }
    [[nodiscard]] std::shared_ptr<Screen> getTop() const noexcept {
        return screens.empty() ? nullptr : screens.back();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return screens.size();
    }
    [[nodiscard]] bool empty() const noexcept {
        return screens.empty();
    }

    // Whether the system back pops the stack, which it does while a screen lies under the top one.
    [[nodiscard]] bool canGoBack() const noexcept {
        return screens.size() > 1;
    }
    [[nodiscard]] bool isTransitioning() const noexcept {
        return change.has_value();
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }

    // A hidden stack draws nothing, and its top screen disappears until it shows again.
    void setShown(bool value);
    [[nodiscard]] bool isShown() const noexcept {
        return shown;
    }

    // Whether a finger that drags from the edge where the interface starts goes back, or nothing for the choice of the navigation, which follows the system without one of its own.
    void setEdgeBack(std::optional<bool> value) noexcept {
        edgeBack = value;
    }
    [[nodiscard]] const std::optional<bool>& getEdgeBack() const noexcept {
        return edgeBack;
    }

    [[nodiscard]] const Region& getRegion() const noexcept {
        return region;
    }

    // Tells that the list of screens changed, once the change starts.
    core::Signal<NavigationStack&> changed;

  private:
    friend class EdgeBackView;
    friend class Navigation;
    friend class NavigationSplit;

    // A node of the screen that comes that flies from the place of the node of the same `transitionId` in the screen that leaves, which hides meanwhile, to its own place in the area of the stack at rest.
    struct SharedElement {
        NodeHandle outgoing;
        NodeHandle incoming;
        math::Rect2D source;
        math::Rect2D area;
    };

    struct Change {
        std::shared_ptr<Screen> outgoing;
        std::shared_ptr<Screen> incoming;
        std::vector<std::shared_ptr<Screen>> removed;
        NavigationTransition transition;
        NavigationEffects::Played effect;
        bool backward = false;
        float elapsed = 0.0F;

        // How long the change waited for the screen that comes before it started to move.
        float waited = 0.0F;
        bool moving = false;
        std::vector<SharedElement> shared{};

        // A finger drags the top screen back, whose share of the way is the progress, and the share that it let go at, from which the change goes on, or goes back to where it was while it returns.
        bool dragged = false;
        float share = 0.0F;
        bool returning = false;
    };

    void checkOpen() const;
    void checkJoining(const std::vector<std::shared_ptr<Screen>>& next) const;

    // Starts a change to the list of screens, which plays its transition from the next frame or ends at once.
    void apply(std::vector<std::shared_ptr<Screen>> next, const NavigationTransition& transition);
    void finish();

    // Ends the change that plays, and those that the hooks of its screens start as it ends, so the next change works on the list of screens that they leave.
    void settle();
    void release(const std::shared_ptr<Screen>& screen);

    // Whether the top screen shows: the stack shows, and so does the screen whose GUI holds its area, if any.
    [[nodiscard]] bool isActive() const;

    // Starts to take the top screen back under a finger once its `back` hook agreed, and returns whether it did. The screen under it appears and the list of screens stays as it is until the finger lets go.
    [[nodiscard]] bool beginBack();

    // Moves the screens to a share of the way back, and lets go of them, which goes back past half of the way or with a speed of a width per second that way, and otherwise returns the top screen to its place.
    void dragBack(float share) noexcept;
    void releaseBack(float speed);

    // The list loses the top screen and the change plays the rest of its way, or the screens hear that they go back to where they were and the change plays its way in reverse.
    void commitBack();
    void returnBack();

    // Moves the transition on and finishes it once it played. It starts once the GUI of the screen that comes laid out with every picture it shows, or once it waited `Navigation::kReadyWait` for them.
    void advance(float deltaSeconds);

    // Takes the screens from the index up out of the stack without hooks or transition, and puts screens on top the same way, which a split does as it collapses and expands.
    [[nodiscard]] std::vector<std::shared_ptr<Screen>> detach(std::size_t index);
    void attach(std::vector<std::shared_ptr<Screen>> moved);

    [[nodiscard]] float getProgress() const;

    // Pairs the shared elements of the two screens once the change starts to move, flies them above both screens with the progress of the change and shows the screens as they are once it ends.
    void pairShared();
    void flyShared();
    static void endShared(const Change& ended);

    Navigation& navigation;
    Region region;
    std::vector<std::shared_ptr<Screen>> screens;
    std::optional<Change> change;
    std::uint64_t generation = 0;
    std::optional<bool> edgeBack;

    // The edge that hears the finger, and whether the press on it asked to go back already.
    std::shared_ptr<PointerRegion> edgeRegion = std::make_shared<PointerRegion>();
    bool edgeAsked = false;
    bool shown = true;
    bool closed = false;
};

} // namespace haylen::ui
