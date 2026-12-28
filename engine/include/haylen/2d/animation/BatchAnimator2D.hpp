#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::animation2d {

// Plays the animations of a shared set on the members of a batch, such as the sprites of a `graphics2d::AnimatedBatch2D`, each with its own animation, time and speed, advanced in C++ without a call from scripts per member. The animations all count seconds or all count ticks.
class BatchAnimator2D final {
  public:
    // Runs with the index of a member whose shown frame changed: inside `play`, `seek` and `addAnimation` on the calling thread, and inside `update` and `step` on the threads that advance the members, for different members at once.
    using FrameCallback = std::function<void(std::size_t member)>;

    class StateGraphTarget;

    // Batches this large advance their members on the worker pool while the frame thread takes its own share.
    static constexpr std::size_t kParallelMembers = 4096;
    static constexpr std::size_t kParallelGrain = 2048;

    // Adds or replaces an animation, and the members that play a replaced animation show the frame of their time among its new frames. Throws `std::invalid_argument` for an animation without a name or frames, or of the other unit than the animations the batch has.
    void addAnimation(std::string name, SpriteAnimation2D animation);
    [[nodiscard]] bool hasAnimation(std::string_view name) const noexcept;
    [[nodiscard]] std::vector<std::string> getAnimationNames() const;

    // Adds a member that plays an animation from its start, and returns its index. Throws `std::invalid_argument` for an animation the batch lacks.
    std::size_t add(std::string_view animation, float speed = 1.0F);
    void remove(std::size_t index);

    // Removes many members in one pass. The indices ascend, and wrong ones throw `std::invalid_argument` or `std::out_of_range` and remove none.
    void remove(std::span<const std::uint32_t> indices);
    void clear() noexcept;
    void reserve(std::size_t count);
    [[nodiscard]] std::size_t size() const noexcept {
        return states.size();
    }

    // Switches a member to an animation, from its start unless it already plays it and `restart` is false.
    void play(std::size_t index, std::string_view animation, bool restart = false);
    [[nodiscard]] const std::string& getAnimation(std::size_t index) const;
    [[nodiscard]] std::size_t getFrame(std::size_t index) const;
    [[nodiscard]] double getTime(std::size_t index) const;

    // The frame a member shows.
    [[nodiscard]] const SpriteFrame2D& getShownFrame(std::size_t index) const;

    // Moves a member to a time of its animation and shows its frame there.
    void seek(std::size_t index, double value);

    // The length of one full pass of the animation of a member.
    [[nodiscard]] double getCycleDuration(std::size_t index) const;
    [[nodiscard]] float getSpeed(std::size_t index) const;
    void setSpeed(std::size_t index, float value);

    // Advances every member by the time, in seconds or in whole ticks as the animations count, times its speed, and lists the members whose one-shot animation ended. Each throws `std::logic_error` for animations of the other unit.
    void update(float deltaSeconds, core::JobSystem* jobs = nullptr);
    void step(std::uint32_t count, core::JobSystem* jobs = nullptr);

    // Whether the animations count seconds, which `update` moves, or ticks, which `step` moves. An animator without animations takes both.
    [[nodiscard]] bool canUpdate() const noexcept {
        return !ticks;
    }
    [[nodiscard]] bool canStep() const noexcept {
        return ticks || animations.empty();
    }

    // Whether a member plays an animation that loops or has not reached its end, at a speed other than 0.
    [[nodiscard]] bool isPlaying() const noexcept;

    // The members whose one-shot animation ended in the last update or step, in index order.
    [[nodiscard]] std::span<const std::size_t> getFinished() const noexcept {
        return endedMembers;
    }

    FrameCallback onFrame;

    // Emits the members whose one-shot animation ended, once per update that ended any.
    core::Signal<std::span<const std::size_t>> completed;

  private:
    struct State {
        double time = 0.0;
        std::uint32_t animation = 0;
        std::uint32_t frame = 0;
        float speed = 1.0F;
        bool ended = false;
        bool justEnded = false;
    };

    [[nodiscard]] std::uint32_t findAnimation(std::string_view name) const;
    void check(std::size_t index) const;
    static void requireFinite(double value);
    void advance(float amount, core::JobSystem* jobs);

    // Shows the frame of the time of a member, which plays on when its animation has not ended at that time.
    void showTime(std::size_t index);

    // Tells the state graphs which members leave, in ascending order.
    void moveTargets(std::span<const std::uint32_t> removed) noexcept;
    void reportFrame(std::size_t index) const;

    std::vector<std::string> names;
    std::vector<SpriteAnimation2D> animations;
    std::vector<State> states;
    std::vector<std::size_t> endedMembers;

    // The targets that play on a member, each of which holds the animator and leaves the list as it ends.
    std::vector<StateGraphTarget*> targets;
    bool ticks = false;
};

// The target of a state graph player that plays the animations of the states on one member of a batch animator, such as one sprite of an animated batch. It follows its member as the members before it leave, and once its own member left it plays nothing and `requireCharacter` throws.
class BatchAnimator2D::StateGraphTarget final : public animation::StateGraphPlayer::Target {
  public:
    // Throws `std::invalid_argument` for a member the batch lacks.
    StateGraphTarget(std::shared_ptr<BatchAnimator2D> target, std::size_t index);
    ~StateGraphTarget() override;

    StateGraphTarget(const StateGraphTarget&) = delete;
    StateGraphTarget& operator=(const StateGraphTarget&) = delete;

    void requireCharacter() const override;

    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] bool canBlend() const override;
    [[nodiscard]] float getDuration(std::string_view clip) const override;
    [[nodiscard]] double getTime() const override;
    [[nodiscard]] double getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) override;
    void blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) override;

  private:
    friend class BatchAnimator2D;

    // Counts the member down by those that leave before it.
    void leave(std::span<const std::uint32_t> removed) noexcept;

    std::shared_ptr<BatchAnimator2D> animator;
    std::size_t member = 0;
    bool gone = false;
};

} // namespace haylen::animation2d
