#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Tween.hpp"

namespace haylen::core {

class PropertyTween;

// Plays root tweens on the frame clock. Each tween runs by its process mode on scaled or unscaled time, frame tweens advance in `update` and fixed-step tweens in `fixedUpdate`, and tweens with a tag share the time scale of their group. Updating allocates nothing, so thousands of tweens can run at once. The built-in plugin `haylen.tweens` owns the manager of an engine and provides it as this service.
class TweenManager final {
  public:
    static constexpr std::string_view kService = "haylen.core.TweenManager";

    TweenManager() = default;
    ~TweenManager();

    TweenManager(const TweenManager&) = delete;
    TweenManager& operator=(const TweenManager&) = delete;

    // Starts playing the tween on the next update. A tween plays in one manager or timeline at a time. Throws `std::logic_error` once the manager closed.
    void add(std::shared_ptr<Tween> tween);

    void update(const FrameClock& clock);

    // Makes the frame tweens that have not played yet start at their beginning in the next update, whatever time it counts, which the manager of the scenes and the navigation call once they built something, so the time that it took never eats the start of the tweens that came with it.
    void holdNew() noexcept;

    // Advances fixed-step tweens by one fixed step of the clock.
    void fixedUpdate(const FrameClock& clock);

    // Whether the system asks for reduced motion, which the engine follows every frame, so root tweens shorten or skip as their motion reduction says.
    void setReducedMotion(bool value) noexcept {
        reducedMotion = value;
    }
    [[nodiscard]] bool isReducedMotion() const noexcept {
        return reducedMotion;
    }

    // Makes the tween the only one animating its fields: every other tween gives up the same fields of the same targets, and tweens left with nothing to animate are cancelled.
    void overwrite(const PropertyTween& tween);

    // Cancels every tween, or tween inside a timeline, that animates the target.
    void cancelTarget(const Lifetime& target);

    // Acts on every root tween with the tag.
    void cancelTag(std::string_view tag);
    void completeTag(std::string_view tag, const Tween::Completion& completion = {});
    void pauseTag(std::string_view tag, bool paused);

    // Scales the time of every tween with the tag, including tweens added later.
    void setTagTimeScale(std::string_view tag, float value);
    [[nodiscard]] float getTagTimeScale(std::string_view tag) const noexcept;

    // Cancels every root tween, running their cancel callbacks.
    void cancelAll();

    // Drops every tween without running any callback, which is what shutdown needs.
    void clear() noexcept;

    // Drops every tween without running any callback and plays no tween from then on, which the stop of the app needs.
    void close() noexcept;

    // Whether a tween plays that the clock advances, by its process mode and the pause, which keeps an app that redraws on change drawing until the tween ends.
    [[nodiscard]] bool isAnimating(const FrameClock& clock) const;

    // Counts the root tweens that are still alive, including delayed, paused and finished ones that do not auto-remove.
    [[nodiscard]] std::size_t size() const noexcept;

  private:
    friend class Timeline;

    // A tag keeps its group while a tween in the manager uses it or while its time scale is not 1. Other groups are free for the next tag, so tags that come and go never pile up.
    struct Group {
        std::string tag;
        float timeScale = 1.0F;
        std::size_t users = 0;
        bool free = false;
    };

    // A tween that shortens under reduced motion plays this many times faster.
    static constexpr float kShortenedSpeed = 4.0F;

    // Whether the tween is alive and plays in this manager, which a tween that joined a timeline no longer does.
    [[nodiscard]] bool isManaged(const Tween& tween) const noexcept;
    [[nodiscard]] std::size_t getGroup(std::string_view tag);
    void advanceAll(const FrameClock& clock, bool fixed);
    [[nodiscard]] std::vector<std::shared_ptr<Tween>> collectTagged(std::string_view tag) const;

    // Takes a tween out of the manager because it joined a timeline.
    void detach(Tween& tween);
    void finishUpdate();
    void releaseUnusedGroups() noexcept;

    std::vector<std::shared_ptr<Tween>> tweens;
    std::vector<std::shared_ptr<Tween>> pending;
    std::vector<Group> groups{Group{}};
    bool updating = false;
    bool reducedMotion = false;
    bool closed = false;
};

} // namespace haylen::core
