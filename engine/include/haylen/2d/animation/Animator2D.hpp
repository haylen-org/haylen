#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/Clip2D.hpp"
#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/FadeProgress.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::animation2d {

// Handle to the `animator2d` component of a 2D node, which `Animation2DPlugin::getAnimatorType` names. The animator keeps a pose of its skeleton and plays the clips of the skeleton on it by name in the update phase of the nodes plugin: its clip over the rest pose, then its layers over it in order, each mixed by its weight, before it solves the constraints, computes the world transforms of the bones in the space of its node and runs its skeleton modifiers over them, where the `skeleton2d` component of the node draws the pose. It then hands every track of a plugin that the clips of its skeleton key the value of each of its targets, and a blend node of a plugin sets the weights of the layers it blends before each update samples them. Its events reach the listeners after the update phase, once every animator of the frame moved. The properties `clip`, `time`, `speed`, `loop`, `paused` and `holding` of the component are the ones of this handle, while the layers, the modifiers and the skeleton are not properties, so a saved animator keeps the name of its clip and gets the others from the app again. Every method throws `std::logic_error` once the node is gone and `std::invalid_argument` once it holds no animator.
class Animator2D final {
  public:
    // A layer over the clip of the animator, which plays a clip of the skeleton of its own and mixes it over the pose by its weight, after the clip of the animator and the layers added before it. A clip of a 2D skeleton moves only the bones and slots that its tracks name, so a layer of an aim moves the arm and leaves the rest to the layers under it.
    struct Layer {
        // The name of a clip of the skeleton.
        std::string clip{};

        // How the layer puts its clip over the layers under it, where an additive layer adds what `Clip2D::sampleAdditive` adds.
        animation::LayerMode mode = animation::LayerMode::Override;

        // How much of the layer shows, from 0 to 1.
        float weight = 1.0F;

        // The bones that the layer moves by their names, each with a weight of its own from 0 to 1, with the slots on them and the inverse kinematics constraints whose chains start at them, while a part it leaves out, the draw order and the targets of plugins keep what the layers under it wrote. An empty mask moves every part that the clip keys.
        std::map<std::string, float, std::less<>> mask{};
        animation::Loop loop = animation::Loop::Loop;
        float speed = 1.0F;

        // Whether the clip of the layer keeps step with the clip of the animator, at the same share of one pass in every update, so a run layer over a walk keeps the feet of both in step whatever their lengths.
        bool sync = false;

        // Whether a clip that plays once holds its last pose once it ends, or leaves the parts it moves to the layers under it.
        bool holding = true;
    };

    // A blend node that a plugin adds to `haylen.animation.BlendNodes`, which sets the weights of the layers of the animator that it names, in their order, in every update, from the parameter of the blend that the app moves, such as a blend of walking and running by the speed of a character.
    struct Blend {
        std::string node{};
        std::vector<std::string> layers{};
    };

    // The state of the animator for the snapshots of a simulation: the clip it names, how the next clip starts, the speed it moves to with the rate of that change, whether a clip that plays once holds its last pose, and the clip of the animator and of each layer, in their order, with the place of its player and the clips that it crossfades out of, the oldest first, the weight and the fade of the weight of each layer, the clips of the blend trees that a state graph player blends with the share they take together, and the parameter of its blend.
    struct State {
        struct Playback {
            // A clip that fades out by its name, with the place of its player and the fade that brings in the clip after it.
            struct Leaving {
                std::string clip{};
                ClipPlayer2D::State player{};
                animation::FadeProgress progress{};
            };

            std::optional<ClipPlayer2D::State> player{};
            std::vector<Leaving> leaving{};
        };

        struct Layer {
            std::string name{};
            std::string clip{};
            float weight = 0.0F;
            float target = 0.0F;
            float rate = 0.0F;
            Playback playback{};
        };

        std::string clip{};
        ClipPlayer2D::Options options{};
        float speedTarget = 1.0F;
        float speedRate = 0.0F;
        bool holding = true;
        Playback playback{};
        // A clip of a blend tree by the key of its leaf, with its mask by bone names, its weight, whether it adds and shows, its group and the place of its player.
        struct Leaf {
            std::uint64_t key = 0;
            std::string clip{};
            animation::BlendTree::Mask mask{};
            float weight = 0.0F;
            bool additive = false;
            bool shows = false;
            std::optional<std::size_t> group{};
            ClipPlayer2D::State player{};
        };

        // A skeleton modifier by its name, with its weight, the weight it fades to at its rate, and what it keeps between updates.
        struct Modifier {
            std::string name{};
            float weight = 0.0F;
            float target = 0.0F;
            float rate = 0.0F;
            std::vector<float> values{};
        };

        std::vector<Layer> layers{};
        std::vector<Leaf> leaves{};
        float treeWeight = 0.0F;
        math::Vec2 blendParameter{};
        std::vector<Modifier> modifiers{};

        // Whether the modifiers start from the pose as it is with the next update, as they do once the node was off.
        bool rested = false;
    };

    class StateGraphTarget;

    // Throws `std::invalid_argument` for a component of another type.
    explicit Animator2D(nodes::Component animator);

    [[nodiscard]] bool isValid() const noexcept {
        return component.isValid();
    }
    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // The skeleton whose clips the animator plays, which many animators share. A new skeleton gives the animator a new pose at its rest and starts its clip and the clips of its layers again, and null takes the pose away. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a skeleton whose clips key a track that no plugin added, and `std::invalid_argument` for a skeleton that lacks a bone that the mask of a layer names or whose clip ends before the time that the animator was given.
    [[nodiscard]] const std::shared_ptr<const Skeleton2D>& getSkeleton() const;
    void setSkeleton(std::shared_ptr<const Skeleton2D> value);

    // The pose that the animator plays its clips on, as of the last update, or null without a skeleton. The skin, the attachments, the colors and the targets of inverse kinematics are the app's to set, while the clips write the bones in every update that one plays, and while the animator holds modifiers, they and the modifiers alone do.
    [[nodiscard]] const std::shared_ptr<Pose2D>& getPose() const;

    // The pose of the animator of a node, or null for a node without an animator or an animator without a skeleton, which the `skeleton2d` component draws.
    [[nodiscard]] static const Pose2D* findPose(const nodes::Node& node);

    // The name of the clip that plays, or that waits until the skeleton holds a clip of the name, which is empty when the animator plays nothing.
    [[nodiscard]] const std::string& getClip() const;

    // Plays the clip of the name from its start, or from its end while the speed is negative, or stops for an empty name. The clip that the animator has already goes on as it plays, and `setTime` starts it over. Throws `std::invalid_argument` for an animator without a skeleton and a name that no clip of its skeleton has.
    void setClip(std::string_view name);

    // Whether a clip plays, and that clip, or null.
    [[nodiscard]] bool isPlaying() const;
    [[nodiscard]] const Clip2D* getPlayingClip() const;

    // These work as those of `ClipPlayer2D`, with its errors. While no clip plays, they set how the next clip starts. A paused animator holds the time and the fades of its layers too.
    [[nodiscard]] float getTime() const;
    void setTime(float value);
    [[nodiscard]] float getSpeed() const;
    void setSpeed(float value);

    // Moves the speed to `speed` evenly over `seconds` of updates, or at once for zero seconds, so a walk slows to a stop or turns to play backward without a jump, across the clips that start while it changes. Setting the speed ends the change. While no clip plays, or the animator is paused, the speed holds. Throws `std::invalid_argument` for a speed that is not finite and seconds that are not finite or below zero.
    void fadeSpeed(float speed, float seconds = 0.0F);
    [[nodiscard]] bool isPaused() const;
    void setPaused(bool value);
    [[nodiscard]] animation::Loop getLoop() const;
    void setLoop(animation::Loop value);
    [[nodiscard]] bool isFinished() const;

    // Whether a clip that plays once holds its last pose once it ends, which it does by default, or lets go of the pose there, so the parts it moved go back to the rest pose under the layers.
    [[nodiscard]] bool isHolding() const;
    void setHolding(bool value);

    // The seconds of the playing clip that played since it started, as `ClipPlayer2D::getElapsed` counts them, or zero while no clip plays.
    [[nodiscard]] double getElapsed() const;

    // Adds a layer over the clip of the animator and the layers it holds, which starts its clip from the start. Throws `std::invalid_argument` for an empty name, a name the animator holds already, an animator without a skeleton, a clip that the skeleton lacks, a weight or a weight of the mask outside 0 to 1, a speed that is not finite and a bone of the mask that the skeleton lacks.
    void addLayer(std::string_view name, const Layer& layer);

    // Removes the layer of the name, or does nothing without one. Throws `std::invalid_argument` for a layer that the blend of the animator names.
    void removeLayer(std::string_view name);

    // The names of the layers, from the lowest to the highest.
    [[nodiscard]] std::vector<std::string> getLayers() const;

    // The weight of the layer of the name as of the last update. Throws `std::invalid_argument` for a name of no layer.
    [[nodiscard]] float getLayerWeight(std::string_view name) const;

    // Moves the weight of the layer of the name to `weight` evenly over `seconds` of updates, or at once for zero seconds, so a layer comes in and goes out without a jump. The blend of the animator sets the weights of the layers it names in every update instead. Throws `std::invalid_argument` for a name of no layer, a weight outside 0 to 1 and seconds that are not finite or below zero.
    void fadeLayer(std::string_view name, float weight, float seconds = 0.0F);

    // The blend that sets the weights of layers of the animator, or nothing. Setting it finds its blend node by name, and nothing takes it away. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a blend node that no plugin added, and `std::invalid_argument` for a blend without layers or that names a layer twice or a layer that the animator lacks.
    [[nodiscard]] const std::optional<Blend>& getBlend() const;
    void setBlend(std::optional<Blend> value);

    // The parameter that the blend node reads in every update, such as the speed of a character in its first number, or a direction in both. Throws `std::invalid_argument` for a parameter that is not finite.
    [[nodiscard]] math::Vec2 getBlendParameter() const;
    void setBlendParameter(math::Vec2 value);

    // Adds a skeleton modifier under a name after the modifiers that the animator holds, which moves the pose once the clips and the layers wrote it and the constraints of the skeleton solved it, and binds it to the skeleton, or to the skeleton that the animator takes later. The weight from 0 to 1 mixes what the modifier writes with the pose before it. A modifier belongs to one animator, since it binds to its skeleton, and a copy of the node of the animator holds no modifiers. Throws `std::invalid_argument` for an empty name, a name the animator holds already, no modifier, a modifier that an animator holds already and a weight outside 0 to 1, and as the modifier binds.
    void addModifier(std::string_view name, std::shared_ptr<SkeletonModifier2D> modifier, float weight = 1.0F);

    // Removes the modifier of the name, or does nothing without one. Once the last modifier leaves, the pose is again what the clips wrote.
    void removeModifier(std::string_view name);

    // The modifier of the name, or null.
    [[nodiscard]] std::shared_ptr<SkeletonModifier2D> findModifier(std::string_view name) const;

    // The names of the modifiers, in the order they run.
    [[nodiscard]] std::vector<std::string> getModifiers() const;

    // The weight of the modifier of the name as of the last update. Throws `std::invalid_argument` for a name of no modifier.
    [[nodiscard]] float getModifierWeight(std::string_view name) const;

    // Moves the weight of the modifier of the name to `weight` evenly over `seconds` of updates, or at once for zero seconds, so a cape comes to rest without a jump of the pose. Throws `std::invalid_argument` for a name of no modifier, a weight outside 0 to 1 and seconds that are not finite or below zero.
    void fadeModifier(std::string_view name, float weight, float seconds = 0.0F);

    // Copies the state of the animator into `state`, reusing its memory, so a `core::StatePart` of the animator keeps it by step.
    void save(State& state) const;

    // Takes the animator back to a state that `save` copied, playing again by name the clips that it names when others play, without the events between, and poses the pose at it at once, which the modifiers move again in the next update. Throws `std::invalid_argument` for a state of an animator with other layers or other modifiers, or that plays a clip that the skeleton of the animator lacks.
    void restore(const State& state);

    // Hashes the state of the animator in a fixed order, the numbers by their bits.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Calls the slot for each event that the playing clip or a clip of a layer passes and for the end of such a clip that plays once, after the update phase of the frame.
    core::Connection onEvent(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options = {});
    core::Connection onComplete(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options = {});

    friend bool operator==(const Animator2D& lhs, const Animator2D& rhs) noexcept {
        return lhs.component == rhs.component;
    }

  private:
    // Throws `std::invalid_argument` for an animator without a skeleton and a name that no clip of its skeleton has.
    void requireClip(std::string_view name) const;

    nodes::Component component;
};

// The target of a state graph player that plays the clips of the states on an animator, or on one of its layers, each in a loop, which crossfades from the clip of the state before over the fade of each transition: that clip plays on without reporting its events and gives way to the new clip. Players on several layers of one animator make layers of states. The clips of the blend trees of states blend on the clip of the animator, over its clip and under its layers: each part of each bone takes the weights of the clips that override it, which the animator sums up for each bone, so a part that a mask leaves out keeps the clip under the trees, while the draw order and the targets of the tracks of plugins follow the clips without a mask. The heaviest clip of a group that keeps step leads it and reports its events, and the other clips of the group follow its share of a pass and report none. The clips that a tree adds go over them by their weights, as an additive layer adds its clip. A target on a layer blends no tree.
class Animator2D::StateGraphTarget final : public animation::StateGraphPlayer::Target {
  public:
    // Plays on the clip of the animator for an empty layer name, or on the layer of the name, which the animator must hold whenever the player plays a state.
    explicit StateGraphTarget(Animator2D target, std::string layerName = {}) : animator(std::move(target)), layer(std::move(layerName)) {}

    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] bool canBlend() const override;
    [[nodiscard]] float getDuration(std::string_view clip) const override;
    [[nodiscard]] double getTime() const override;
    [[nodiscard]] double getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) override;
    void blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) override;

  private:
    Animator2D animator;
    std::string layer;
};

} // namespace haylen::animation2d
