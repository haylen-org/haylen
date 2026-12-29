#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation2d {

// Plays named sprite animations, whose current frame a sprite shows through `graphics2d::AtlasRegion2D`. Its signals emit inside `update` and `step`: for every frame the time enters, in order, even the frames a long step passes, with the events of each frame, and when a non-looping animation ends. The events of the first frame emit with the first update after an animation starts.
class SpriteAnimator2D final : public std::enable_shared_from_this<SpriteAnimator2D> {
  public:
    class StateGraphTarget;

    // A moment that the animator reports: the animation that plays, the name of an event of a frame, which `eventFired` alone gives, the time of the animator and the frame, counted from zero. The texts live as long as the call of the slot.
    struct Moment {
        std::string_view animation;
        std::string_view event{};
        double time = 0.0;
        std::size_t frame = 0;
    };

    static void describe(core::TypeBuilder<SpriteAnimator2D>& type);

    void add(std::string name, SpriteAnimation2D animation);
    [[nodiscard]] bool has(std::string_view name) const;
    [[nodiscard]] const SpriteAnimation2D& getAnimation(std::string_view name) const;

    // Switches animations and clears the queue. Playing the current animation again keeps its time unless `restart` is set.
    void play(std::string_view name, bool restart = false);

    // Plays an animation once the current pass ends: when a one-shot animation finishes or a looping one completes the cycle it is in. A finished one-shot animation hands over at once. Queued animations play in order, each from its first frame, even the animation that just finished.
    void queue(std::string_view name);
    void clearQueue() noexcept {
        pending.clear();
    }
    [[nodiscard]] std::size_t getQueuedCount() const noexcept {
        return pending.size();
    }

    // The time of the current animation in seconds, or in ticks for one that counts ticks. Setting it shows the frame there without signals, such as when a character turns and keeps the step it was on, and does nothing before the first `play`.
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    void setTime(double value);

    // Holds the time where it stands, whatever plays, until it is no longer paused.
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }
    void setPaused(bool value) noexcept {
        paused = value;
    }

    // Advances an animation that counts seconds, or one that counts ticks by whole ticks. Each throws `std::logic_error` for an animation of the other kind.
    void update(float deltaSeconds);
    void step(std::uint32_t ticks);

    // The frame the current animation shows, or nothing without a current animation.
    [[nodiscard]] const SpriteFrame2D* getShownFrame() const;

    [[nodiscard]] const std::string& getCurrent() const noexcept {
        return current;
    }
    [[nodiscard]] std::size_t getFrame() const noexcept {
        return frame;
    }

    // Whether an update moves its time: an animation plays, it is not paused and it has not ended.
    [[nodiscard]] bool isPlaying() const noexcept;
    [[nodiscard]] bool isFinished() const noexcept;

    float speed = 1.0F;

    // The point of the untrimmed frame a sprite stands on, as a share of its size, for the frames without a pivot of their own.
    math::Vec2 pivot{0.5F, 0.5F};

    // Emits every frame the time enters, every event of such a frame, and the end of a non-looping animation once it reaches it.
    core::Signal<const Moment&> frameEntered;
    core::Signal<const Moment&> eventFired;
    core::Signal<const Moment&> completed;

  private:
    // A step that spans more passes than this runs only the last ones, so one call never visits an unbounded number of frames.
    static constexpr double kMaxPasses = 2.0;

    void advance(const SpriteAnimation2D& active, float amount);
    void enter(std::size_t shown);
    std::map<std::string, SpriteAnimation2D, std::less<>> animations;
    std::string current;
    std::deque<std::string> pending;
    double time = 0.0;
    std::size_t frame = 0;

    // Counts the animations played, which tells a step that a listener switched animations.
    std::uint64_t plays = 0;
    bool paused = false;
    bool entered = false;
    bool completeReported = false;
};

// The target of a state graph player that plays the animations of the states on a sprite animator, from the time the player gives, and switches at once.
class SpriteAnimator2D::StateGraphTarget final : public animation::StateGraphPlayer::Target {
  public:
    explicit StateGraphTarget(std::shared_ptr<SpriteAnimator2D> target) : animator(std::move(target)) {}

    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] bool canBlend() const override;
    [[nodiscard]] float getDuration(std::string_view clip) const override;
    [[nodiscard]] double getTime() const override;
    [[nodiscard]] double getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) override;
    void blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) override;

  private:
    std::shared_ptr<SpriteAnimator2D> animator;
};

} // namespace haylen::animation2d
