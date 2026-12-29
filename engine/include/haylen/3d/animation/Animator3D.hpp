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

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/FadeProgress.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::animation3d {

// Handle to the `animator3d` component of a 3D node, which `Animation3DPlugin::getAnimatorType` names. The animator holds the clips that the app gives it and plays one of them by name in the update phase of the nodes plugin. It writes the position, rotation and scale tracks of the bones of its skeleton into its pose, over the rest pose of the bones that no clip moves, then puts its layers over them in order, and writes the tracks of the nodes of its subtree, found by their names when a clip starts, into the nodes. A track whose property names a track that a plugin added to `haylen.animation.Tracks`, such as `effects.glow`, hands that track its value for its target in every update, and a blend node of a plugin sets the weights of the layers it blends before each update samples them. Its events reach the listeners after the update phase, once every animator of the frame moved. The properties `clip`, `time`, `speed`, `loop`, `paused` and `holding` of the component are the ones of this handle, while the clips, the layers and the skeleton are not properties, so a saved animator keeps the name of its clip and gets its clips and layers from the app again. Every method throws `std::logic_error` once the node is gone and `std::invalid_argument` once it holds no animator.
class Animator3D final {
  public:
    // A layer over the clip of the animator, which plays a clip of its own and puts it over the bones of the skeleton by its weight, after the clip of the animator and the layers added before it. Layers move bones alone, while the tracks of nodes follow the clip of the animator.
    struct Layer {
        // The name of a clip of the animator.
        std::string clip{};

        // How the layer puts its clip over the layers under it, where an additive layer adds a clip that `Clip3D::toAdditive` made.
        animation::LayerMode mode = animation::LayerMode::Override;

        // How much of the layer shows, from 0 to 1.
        float weight = 1.0F;

        // The bones that the layer moves by their names, each with a weight of its own from 0 to 1, while a bone it leaves out keeps what the layers under it wrote. An empty mask moves every bone.
        std::map<std::string, float, std::less<>> mask{};
        animation::Loop loop = animation::Loop::Loop;
        float speed = 1.0F;

        // Whether the clip of the layer keeps step with the clip of the animator, at the same share of one pass in every update, so a run layer over a walk keeps the feet of both in step whatever their lengths.
        bool sync = false;

        // Whether a clip that plays once holds its last pose once it ends, or leaves the bones to the layers under it.
        bool holding = true;
    };

    // How the animator crossfades into a clip: the clip that fades out plays on without its events and gives way to the new clip on the bones of the pose and on the nodes of the subtree, under the layers.
    struct Crossfade {
        // The seconds of the fade, or zero to play the new clip at once.
        float seconds = 0.0F;

        // The curve that the share of the new clip grows along.
        math::Easing::Type curve = math::Easing::Type::Linear;

        // Whether the clip that fades out keeps step with the new clip, at the same share of one pass.
        bool sync = false;

        // The seconds of the fade that passed already, so a tool shows any moment of a crossfade.
        float elapsed = 0.0F;

        // The time that the new clip starts at, which is its start, or its end while the speed is negative, without one.
        std::optional<float> time{};

        // The name of the clip that fades out, which is the clip that plays for an empty name, and the time it goes on from, which is the time it reached, or its start for a clip that this names, without one.
        std::string_view from{};
        std::optional<float> fromTime{};
    };

    // A blend node that a plugin adds to `haylen.animation.BlendNodes`, which sets the weights of the layers of the animator that it names, in their order, in every update, from the parameter of the blend that the app moves, such as a blend of walking and running by the speed of a character.
    struct Blend {
        std::string node{};
        std::vector<std::string> layers{};
    };

    // How the animator takes the motion of the root bone of its skeleton out of the pose, so a walk that the clip carries across the ground moves the character instead of leaving it behind: the move of the bone across the ground, and with `vertical` its height, and with `rotation` its turn around up, leave the pose, which keeps the bone over its rest, and reach the node or the app.
    struct RootMotion {
        // The name of the root bone, such as the hips.
        std::string bone{};

        // Whether the height of the bone leaves the pose too, as a jump that a physics character carries, or stays in it, as the bounce of a walk does.
        bool vertical = false;

        // Whether the turn of the bone around up leaves the pose and turns the node, as a clip of a turn on the spot does.
        bool rotation = true;

        // Whether the animator moves and turns its node by the motion in every update, or leaves the node where it is for the app, which reads `getRootDelta`, such as to hand it to a physics character.
        bool moveNode = true;
    };

    // The motion of the root bone in the last update: the move in the space of the parent of the node, which the scale of the node sizes, the turn around the up axis of the node in radians, and the seconds of the update.
    struct RootDelta {
        math::Vec3 position{};
        float turn = 0.0F;
        float seconds = 0.0F;
    };

    // The state of the animator for the snapshots of a simulation: the clip it names, how the next clip starts, whether a clip that plays once holds its last pose, the place of the player of its clip, the speed it moves to with the rate of that change, the clips that it crossfades out of, the oldest first, the weight, the fade and the place of the player of each layer, in their order, the clips of the blend trees that a state graph player blends with the share they take together, and the parameter of its blend.
    struct State {
        struct Layer {
            std::string name{};
            float weight = 0.0F;
            float target = 0.0F;
            float rate = 0.0F;
            std::optional<ClipPlayer3D::State> player{};
        };

        // A clip that fades out by its name, with the place of its player and the fade that brings in the clip after it.
        struct Leaving {
            std::string clip{};
            ClipPlayer3D::State player{};
            animation::FadeProgress progress{};
        };

        // A clip of a blend tree by the key of its leaf, with its mask, its weight, whether it adds and shows, its group and the place of its player.
        struct Leaf {
            std::uint64_t key = 0;
            std::string clip{};
            animation::BlendTree::Mask mask{};
            float weight = 0.0F;
            bool additive = false;
            bool shows = false;
            std::optional<std::size_t> group{};
            ClipPlayer3D::State player{};
        };

        std::string clip{};
        ClipPlayer3D::Options options{};
        bool holding = true;
        std::optional<ClipPlayer3D::State> player{};
        float speedTarget = 1.0F;
        float speedRate = 0.0F;
        std::vector<Leaving> leaving{};
        std::vector<Layer> layers{};
        std::vector<Leaf> leaves{};
        float treeWeight = 0.0F;
        math::Vec2 blendParameter{};

        // A skeleton modifier by its name, with its weight, the weight it fades to at its rate, and what it keeps between updates.
        struct Modifier {
            std::string name{};
            float weight = 0.0F;
            float target = 0.0F;
            float rate = 0.0F;
            std::vector<float> values{};
        };

        std::vector<Modifier> modifiers{};

        // Whether the modifiers start from the pose as it is with the next update, as they do once the node was off.
        bool rested = false;

        // The origin of the tree of the node, around which what the modifiers keep stands.
        math::DVec3 origin{};
    };

    class StateGraphTarget;

    // Throws `std::invalid_argument` for a component of another type.
    explicit Animator3D(nodes::Component animator);

    [[nodiscard]] bool isValid() const noexcept {
        return component.isValid();
    }
    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Adds a clip by its name, and starts it when the animator names it and plays nothing. Throws `std::invalid_argument` for no clip, a clip without a name, a name the animator holds already and a track of a plugin that the clip keys with other values than one to four numbers, and as `setClip` for the properties that a clip it starts keys and for a time of the animator past the end of that clip, which leaves the animator without the clip.
    void addClip(std::shared_ptr<const Clip3D> clip);

    // Removes the clip of the name, or does nothing without one. The animator stops when it plays that clip, and keeps its name, so the clip plays again once a clip of the name returns. A blend tree that plays it stops it too.
    void removeClip(std::string_view name);

    [[nodiscard]] const std::vector<std::shared_ptr<const Clip3D>>& getClips() const;

    // The name of the clip that plays, or that waits until the animator holds a clip of the name, which is empty when the animator plays nothing.
    [[nodiscard]] const std::string& getClip() const;

    // Plays the clip of the name from its start, or from its end while the speed is negative, or stops for an empty name. The clip that the animator has already goes on as it plays, and `setTime` starts it over. Throws `std::invalid_argument` for a name that no clip of the animator has and for a clip that keys a property that a component of the subtree lacks or that takes no keys of its type, which leaves the animator as it was.
    void setClip(std::string_view name);

    // Plays the clip of the name while the clip that plays fades out, with the clips that fade out already going on under it, or the clip that the crossfade names alone. Called again with the clips of the crossfade that goes on, it moves that crossfade to the times it names and allocates nothing, so a paused animator shows any moment between two clips. Throws `std::invalid_argument` for a name that no clip of the animator has, seconds that are not finite or below zero, elapsed seconds outside the fade and a time outside its clip, which leaves the animator as it was.
    void crossfade(std::string_view clip, const Crossfade& with);

    // Whether a clip fades out under the playing clip, which `setClip` ends.
    [[nodiscard]] bool isCrossfading() const;

    // Whether a clip plays, which needs the clip that the animator names among its clips, and that clip, or null.
    [[nodiscard]] bool isPlaying() const;
    [[nodiscard]] std::shared_ptr<const Clip3D> getPlayingClip() const;

    // These work as those of `ClipPlayer3D`, with its errors. While no clip plays, they set how the next clip starts. A paused animator holds the time and the fades of its layers too.
    [[nodiscard]] float getTime() const;
    void setTime(float value);

    // The seconds of the playing clip that played since it started, as `ClipPlayer3D::getElapsed` counts them, or zero while no clip plays.
    [[nodiscard]] double getElapsed() const;
    [[nodiscard]] float getSpeed() const;
    void setSpeed(float value);

    // Moves the speed to `speed` evenly over `seconds` of updates, or at once for zero seconds, so a walk slows to a stop or turns to play backward without a jump, across the clips that start while it changes. Setting the speed ends the change. While no clip plays, or the animator is paused, the speed holds. Throws `std::invalid_argument` for a speed that is not finite and seconds that are not finite or below zero.
    void fadeSpeed(float speed, float seconds = 0.0F);
    [[nodiscard]] bool isPaused() const;
    void setPaused(bool value);
    [[nodiscard]] animation::Loop getLoop() const;
    void setLoop(animation::Loop value);
    [[nodiscard]] bool isFinished() const;

    // Whether a clip that plays once holds its last pose once it ends, which it does by default, or lets go of the pose there, so the bones it moved go back to the rest pose under the layers, while the nodes of its subtree stay where it left them.
    [[nodiscard]] bool isHolding() const;
    void setHolding(bool value);

    // The values of every track of the playing clip, laid out as `Clip3D::sample` writes them, or none while no clip plays.
    [[nodiscard]] std::span<const float> getValues() const;

    // The skeleton that the tracks of bones move, which many animators share. A new skeleton starts a pose at its rest and binds the modifiers to it, and null takes the pose away. Throws as a modifier binds, which leaves the skeleton as it was.
    [[nodiscard]] const std::shared_ptr<const Skeleton3D>& getSkeleton() const;
    void setSkeleton(std::shared_ptr<const Skeleton3D> value);

    // The pose of the skeleton as of the last update, with its model matrices computed, or null without a skeleton.
    [[nodiscard]] const Pose3D* getPose() const;

    // The weights of the morph targets of a node of the subtree of the animator as of the last update, mixed from the tracks of weights of the playing clip and of the clip that fades out, or none for a node that no track of weights keys, whose mesh keeps the weights it holds.
    [[nodiscard]] std::span<const float> getMorphWeights(const nodes3d::Node3D& target) const;

    // Adds a layer over the clip of the animator and the layers it holds, which starts its clip from the start. Throws `std::invalid_argument` for an empty name, a name the animator holds already, a clip that the animator lacks, a weight or a weight of the mask outside 0 to 1, a speed that is not finite and a bone of the mask that the skeleton lacks.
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

    // How the animator takes the motion of the root bone out of the pose, or nothing. The clip of the animator, the clip it crossfades from and its override layers carry the bone by their share of the pose, while additive layers carry none. Throws `std::invalid_argument` for a root motion without a bone, or with a bone that the skeleton lacks, which `setSkeleton` throws too for a skeleton without it.
    [[nodiscard]] const std::optional<RootMotion>& getRootMotion() const;
    void setRootMotion(std::optional<RootMotion> value);

    // The motion that the root bone carried in the last update, which is none without a root motion.
    [[nodiscard]] RootDelta getRootDelta() const;

    // Adds a skeleton modifier under a name after the modifiers that the animator holds, which moves the pose once the clips, the trees and the layers wrote it, and binds it to the skeleton, or to the skeleton that the animator takes later. The weight from 0 to 1 mixes what the modifier writes with the pose before it. A modifier belongs to one animator, since it binds to its skeleton, and a copy of the node of the animator holds no modifiers. Throws `std::invalid_argument` for an empty name, a name the animator holds already, no modifier, a modifier that an animator holds already and a weight outside 0 to 1, and as the modifier binds.
    void addModifier(std::string_view name, std::shared_ptr<SkeletonModifier3D> modifier, float weight = 1.0F);

    // Removes the modifier of the name, or does nothing without one. Once the last modifier leaves, the pose is again what the clips wrote.
    void removeModifier(std::string_view name);

    // The modifier of the name, or null.
    [[nodiscard]] std::shared_ptr<SkeletonModifier3D> findModifier(std::string_view name) const;

    // The names of the modifiers, in the order they run.
    [[nodiscard]] std::vector<std::string> getModifiers() const;

    // The weight of the modifier of the name as of the last update. Throws `std::invalid_argument` for a name of no modifier.
    [[nodiscard]] float getModifierWeight(std::string_view name) const;

    // Moves the weight of the modifier of the name to `weight` evenly over `seconds` of updates, or at once for zero seconds, so a foot comes off the ground in a jump without a jump of the pose. Throws `std::invalid_argument` for a name of no modifier, a weight outside 0 to 1 and seconds that are not finite or below zero.
    void fadeModifier(std::string_view name, float weight, float seconds = 0.0F);

    // Copies the state of the animator into `state`, reusing its memory, so a `core::StatePart` of the animator keeps it by step.
    void save(State& state) const;

    // Takes the animator back to a state that `save` copied, starting again the clip that it names when another one plays, without the events between, and the next update writes the pose and the nodes of that state. Throws `std::invalid_argument` for a state of an animator with other layers or other modifiers, or that plays a clip that the animator no longer holds.
    void restore(const State& state);

    // Hashes the state of the animator in a fixed order, the numbers by their bits.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Calls the slot for each event that the playing clip or a clip of a layer passes and for the end of such a clip that plays once, after the update phase of the frame.
    core::Connection onEvent(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options = {});
    core::Connection onComplete(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options = {});

    friend bool operator==(const Animator3D& lhs, const Animator3D& rhs) noexcept {
        return lhs.component == rhs.component;
    }

  private:
    // Throws `std::invalid_argument` for a name that no clip of the animator has.
    void requireClip(std::string_view name) const;

    // Throws `std::invalid_argument` for a time outside the clip.
    static void requireTime(const Clip3D& clip, const std::optional<float>& time);

    nodes::Component component;
};

// The target of a state graph player that plays the clips of the states on an animator, each in a loop, which crossfades from the clip of the state before as the fade of each transition says: that clip plays on without reporting its events and gives way to the new clip, on the bones of the pose and on the nodes of the subtree, as an override layer under the layers of the animator does. The clips of the blend trees of states blend over the clip of the animator and under its layers, on the bones of the pose: the clips that override by their weights, which the animator sums up for each part of each bone, so a part that a mask leaves out keeps the clip under the trees, and then the clips that add. The heaviest clip of a group that keeps step leads it and reports its events, and the other clips of the group follow its share of a pass and report none, while each clip of no group reports its own.
class Animator3D::StateGraphTarget final : public animation::StateGraphPlayer::Target {
  public:
    explicit StateGraphTarget(Animator3D target) : animator(std::move(target)) {}

    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] bool canBlend() const override;
    [[nodiscard]] float getDuration(std::string_view clip) const override;
    [[nodiscard]] double getTime() const override;
    [[nodiscard]] double getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) override;
    void blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) override;

  private:
    Animator3D animator;
};

} // namespace haylen::animation3d
