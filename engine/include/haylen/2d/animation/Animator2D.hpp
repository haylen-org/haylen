#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::animation2d {

// Plays the clips of a skeleton on a pose in layers: each layer plays a clip with a weight and a crossfade from the clip it played before, and the layers mix over each other in order, so a walk on one layer and an aim on another mix. Every update advances the layers, poses the bones from the rest pose, solves the constraints and computes the world transforms, then reports the events the layers passed, in layer order.
class Animator2D final {
  public:
    static constexpr std::size_t kMaxLayers = 32;

    struct PlayOptions {
        std::size_t layer = 0;
        animation::Loop loop = animation::Loop::Loop;
        float fade = 0.0F;
    };

    // The state of the layers for the snapshots of a simulation: the clip that each layer plays and the clip it fades from, by name, with the place of their players, the fade and the weight.
    struct State {
        struct Layer {
            std::string current{};
            std::optional<ClipPlayer2D::State> currentPlayer{};
            std::string previous{};
            std::optional<ClipPlayer2D::State> previousPlayer{};
            float fade = 0.0F;
            float fadeDuration = 0.0F;
            float weight = 1.0F;
        };

        std::vector<Layer> layers{};
    };

    class StateGraphTarget;

    // Throws `std::invalid_argument` without a pose.
    explicit Animator2D(std::shared_ptr<Pose2D> animatedPose);

    [[nodiscard]] Pose2D& getPose() const noexcept {
        return *pose;
    }
    [[nodiscard]] const std::shared_ptr<Pose2D>& getPosePointer() const noexcept {
        return pose;
    }

    // Plays a clip on a layer from its start, crossfading from the clip the layer played over the fade in seconds. Throws `std::invalid_argument` for a clip the skeleton lacks and a fade below zero, and `std::out_of_range` for a layer past the last.
    void play(std::string_view clip, const PlayOptions& options);
    void stop(std::size_t layer);
    void setLayerWeight(std::size_t layer, float value);
    [[nodiscard]] float getLayerWeight(std::size_t layer) const;

    // The clip a layer plays, empty for a layer that plays nothing.
    [[nodiscard]] std::string_view getLayerClip(std::size_t layer) const;
    [[nodiscard]] float getLayerTime(std::size_t layer) const;

    // The seconds of the clip of a layer that played since it started, as `ClipPlayer2D::getElapsed` counts them.
    [[nodiscard]] float getLayerElapsed(std::size_t layer) const;

    // Moves the clip of a layer to a time, without the events it skips. Throws `std::invalid_argument` for a time outside the clip.
    void setLayerTime(std::size_t layer, float time);

    // Advances the layers, poses the pose and emits the events the layers passed and the ends of the clips that play once, in layer order.
    void update(float deltaSeconds);

    // Poses the pose from the rest pose and the layers at their current times, without advancing them.
    void sample();

    // Copies the state of the layers into `state`, reusing its memory, so a `core::StatePart` of the animator keeps it by step.
    void save(State& state) const;

    // Takes the layers back to a state that `save` copied, playing again by name the clips that it names, and poses the pose at it, without the events between. Throws `std::invalid_argument` for a clip that the skeleton lacks.
    void restore(const State& state);

    // Hashes the state of the layers in a fixed order, the numbers by their bits.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Whether a layer plays a clip that loops or has not reached its end, or still fades out the one before.
    [[nodiscard]] bool isPlaying() const noexcept;

    core::Signal<const animation::Event&> eventFired;

    // Emits the name of a clip that plays once and the time it ended at, once it reaches its end.
    core::Signal<const animation::Event&> completed;

  private:
    struct Layer {
        std::unique_ptr<ClipPlayer2D> current{};
        std::unique_ptr<ClipPlayer2D> previous{};
        float fade = 0.0F;
        float fadeDuration = 0.0F;
        float weight = 1.0F;
    };

    // An event that an update passed, or the end of a clip when it has no event.
    struct Passed {
        const animation::Event* event = nullptr;
        const Clip2D* clip = nullptr;
        float time = 0.0F;
    };

    [[nodiscard]] Layer& getLayer(std::size_t index);

    // Saves a player of a layer, or nothing for no player.
    static void savePlayer(const std::unique_ptr<ClipPlayer2D>& player, std::string& clip, std::optional<ClipPlayer2D::State>& saved);
    void restorePlayer(std::unique_ptr<ClipPlayer2D>& player, const std::string& clip, const std::optional<ClipPlayer2D::State>& saved) const;

    std::shared_ptr<Pose2D> pose;
    std::vector<Layer> layers;

    // Reused by every update, so an animator allocates nothing once they have grown.
    std::vector<Passed> passed;
    Pose2D::Snapshot before;
    Pose2D::Snapshot faded;
};

// The target of a state graph player that plays the clips of the states on one layer of an animator, which crossfades by the fade of each transition, so players on several layers of one animator make layers of states.
class Animator2D::StateGraphTarget final : public animation::StateGraphPlayer::Target {
  public:
    StateGraphTarget(std::shared_ptr<Animator2D> target, std::size_t index) : animator(std::move(target)), layer(index) {}

    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] float getTime() const override;
    [[nodiscard]] float getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, float share, float fade) override;

  private:
    std::shared_ptr<Animator2D> animator;
    std::size_t layer = 0;
};

} // namespace haylen::animation2d
