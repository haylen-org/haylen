#pragma once

namespace haylen::ui {

// The pull of a finger past the start of a vertical list and the gap that it opens over the first row, where a ring shows how far the pull is and that the app refreshes. The pull counts how far the finger went, whatever the scroll physics do past an end, and the gap follows it with the give of a rubber band.
class PullToRefresh final {
  public:
    // What the ring shows: how much of it is closed, how much of its color shows, from 0 to 1, and whether it turns while the app refreshes. The ring keeps its size and fades in once the gap has room for all of it.
    struct Ring {
        float closed = 0.0F;
        float presence = 0.0F;
        bool turning = false;
    };

    // Sets how far a finger pulls until letting go refreshes, how tall the gap stays while the app refreshes, how tall the ring is, how long the view is and whether the system reduces motion, in UI units, before anything else of the frame.
    void setRange(float pullDistance, float restHeight, float ringHeight, float viewLength, bool reducedMotion) noexcept;

    // Takes the travel of the finger past the start of content that lies `start` past it, in the direction of the scroll offset, and returns the part that moves the content.
    [[nodiscard]] double take(double start, double travel) noexcept;

    // Ends the pull and returns whether it went far enough to refresh.
    bool release() noexcept;

    // Moves the gap to its height while the app refreshes and closed otherwise. A finger that holds the list keeps the gap where it is, and a refresh that ends at once still shows its ring for a moment.
    void update(float seconds, bool refreshing, bool held) noexcept;

    // Closes the gap at once, for a list that takes no pull.
    void reset() noexcept;

    // How tall the gap is now, in UI units.
    [[nodiscard]] double getGap() const noexcept;
    [[nodiscard]] double getPull() const noexcept {
        return pull;
    }
    [[nodiscard]] Ring getRing() const noexcept;

    // How much of the pull that refreshes is done, from 0 to 1.
    [[nodiscard]] float getShare() const noexcept;

    // Whether the ring turns, waits or moves, so the list asks for the next frame.
    [[nodiscard]] bool isMoving() const noexcept {
        return working || pull > 0.0 || gap > 0.0;
    }

  private:
    // The give of the gap under a finger, and the frequency of the spring that opens and closes it in radians per second.
    static constexpr double kElasticity = 0.55;
    static constexpr double kSpring = 18.0;
    static constexpr double kSettleDistance = 0.5;

    // The least time that a refresh shows its ring, in seconds, so one that ends at once never flickers.
    static constexpr float kLeastTime = 0.5F;

    // The share of the ring that shows while it turns, and while it waits for the pull where the system reduces motion.
    static constexpr float kTurningShare = 0.75F;

    double distance = 0.0;
    double rest = 0.0;
    double ring = 0.0;
    double view = 0.0;
    double pull = 0.0;
    double gap = 0.0;
    double velocity = 0.0;
    float shownTime = 0.0F;

    // The share of the ring and the height of the gap as a pull that was too short ended, from which the ring opens again as the gap closes.
    float releasedShare = 0.0F;
    double releasedGap = 0.0;

    // Whether the app refreshes, or did for less than the least time, and whether the gap closes after that.
    bool working = false;
    bool worked = false;
    bool reduced = false;
};

} // namespace haylen::ui
