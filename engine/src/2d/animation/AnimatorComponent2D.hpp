#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/animation/ModifierStack2D.hpp"
#include "animation/AnimatorEvent.hpp"
#include "animation/LeavingClips.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/BoneMask2D.hpp"
#include "haylen/2d/animation/Clip2D.hpp"
#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/FadeProgress.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation2d {

// The `animator2d` component type of 2D nodes. Each animator keeps a pose of the skeleton that the app gives it, plays the clips of the skeleton on the pose by name in the update phase, with its layers over its clip, and keeps the events it passes for `deliverEvents`, which runs the listeners outside the phase. The values of the tracks of plugins wait until every animator of every tree moved, since a track may run code of the app that changes an animator. The tracks and the blend nodes of plugins come from `animation::AnimationPlugin`.
class AnimatorComponent2D final : public nodes::ComponentType {
  public:
    // The listeners of one animator, which outlive it while an event for them waits, and which hear nothing once it is gone.
    struct Listeners {
        core::Signal<const animation::Event&> eventFired;
        core::Signal<const animation::Event&> completed;
        bool alive = true;
    };

    struct Entry;

    // An event that an update passed, or the end of a clip that plays once when `event` is null, waiting for the listeners, with the skeleton that holds its clip.
    struct Pending {
        std::shared_ptr<Listeners> listeners{};
        std::shared_ptr<const Skeleton2D> skeleton{};
        const Clip2D* clip = nullptr;
        const animation::Event* event = nullptr;

        // The time a clip that plays once ended at, for a pending end without an event.
        float time = 0.0F;
    };

    // The value of a channel of a pose for the track of a plugin, waiting until every animator moved, with the skeleton that holds the target of the channel.
    struct TrackValue {
        std::shared_ptr<Listeners> listeners{};
        nodes::Node node{};
        std::shared_ptr<const Skeleton2D> skeleton{};
        std::shared_ptr<const std::vector<animation::AnimationPlugin::Track>> tracks{};
        std::size_t channel = 0;
        math::Vec4 value{};
    };

    // What an animator asks its blend node: the blend node, and the weights of the layers that it writes through a view of them, which the blend makes once. A blend node may run code of the app, so the animators ask in `startPhase`, before any pool walks its animators. The animator is null once it is gone or holds another blend.
    struct Blending {
        Entry* entry = nullptr;
        animation::AnimationPlugin::BlendNode node{};
        std::vector<float> weights{};
        varn::dataview::DataView view{};
    };

    // The blends that ask their blend nodes before the phase, the values of the tracks of plugins that the pools of every tree keep until the phase ends and the events until `deliverEvents`, each with the list that a delivery walks, which the next one reuses.
    struct Queue {
        std::vector<std::shared_ptr<Blending>> blends;
        std::vector<TrackValue> trackValues;
        std::vector<TrackValue> writingTracks;
        std::vector<Pending> pending;
        std::vector<Pending> delivering;

        // The modifiers of the animators that updated until `applyModifiers`, with the list that it walks.
        std::vector<std::shared_ptr<ModifierStack2D>> modified;
        std::vector<std::shared_ptr<ModifierStack2D>> modifying;
    };

    // A clip that fades out, which plays on without reporting its events and gives way to the clip after it over the fade, following the share of a pass of that clip when the fade syncs.
    struct LeavingClip {
        std::unique_ptr<ClipPlayer2D> player{};
        animation::FadeProgress progress{};
    };

    // A clip that plays, with the clips that it crossfades out of.
    struct Playback {
        std::unique_ptr<ClipPlayer2D> player{};
        animation::LeavingClips<LeavingClip> leaving{};

        void stop() noexcept;

        // Takes the clips that fade out once another clip starts over the fade: those that fade out already and the clip that plays, which goes on from where it stands, on its way back too for a clip that turns at its ends. Without a clip that plays or for a fade of zero seconds nothing fades out.
        [[nodiscard]] animation::LeavingClips<LeavingClip> takeLeaving(const animation::StateGraph::Fade& given);

        // Fades the clips that `takeLeaving` took out under the clip that plays now, or lets go of them without one.
        void startFade(animation::LeavingClips<LeavingClip> taken) noexcept;

        // Copies the places of the players and the fade into `saved`, reusing its memory.
        void save(Animator2D::State::Playback& saved) const;

        // Takes back the places that `save` copied into the player of the clip that the caller started, and makes the players of the clips that fade out only when they changed.
        void restore(const Animator2D::State::Playback& saved, const std::shared_ptr<const Skeleton2D>& skeleton);
        void mix(core::Fnv1a<std::uint64_t>& hash) const noexcept;
    };

    // One layer of an animator: its settings with the mask they name for the skeleton, the weight it fades to at a rate of weight per second, and the clip it plays.
    struct Layer {
        std::string name{};
        Animator2D::Layer settings{};
        BoneMask2D mask{};
        float target = 0.0F;
        float rate = 0.0F;
        Playback playback{};
    };

    // A clip of a blend tree that a state graph player blends on the animator by the key of its leaf: its player, the mask of its tree by bone names with the mask for the skeleton, the shares of an update, its weight, whether it adds to the pose, whether it shows in the update and showed in the one before, whether it reports its events, and its group with the clip that leads it, or null for a clip that leads or keeps no step.
    struct TreeLeaf {
        std::uint64_t key = 0;
        std::unique_ptr<ClipPlayer2D> player{};
        animation::BlendTree::Mask names{};
        BoneMask2D mask{};
        BoneMask2D shares{};
        float weight = 0.0F;
        bool additive = false;
        bool shows = false;
        bool showed = false;
        bool reports = false;
        std::optional<std::size_t> group{};
        const TreeLeaf* leader = nullptr;
    };

    // One animator, which is the values of its component: the clip it plays or waits for, how it plays, its skeleton with the pose and the tracks of its channels, its layers and its blend.
    struct Entry {
        nodes::Node node{};
        std::shared_ptr<Queue> queue{};
        const animation::AnimationPlugin* animation = nullptr;
        std::string clip{};
        ClipPlayer2D::Options options{};
        bool holding = true;

        // The speed that a change of speed moves to, at a rate of speed per second, which is zero while the speed holds.
        float speedTarget = 1.0F;
        float speedRate = 0.0F;
        Playback playback{};
        std::shared_ptr<const Skeleton2D> skeleton{};
        std::shared_ptr<Pose2D> pose{};
        std::vector<Layer> layers{};
        std::shared_ptr<Listeners> listeners = std::make_shared<Listeners>();

        // The tracks of the channels of the skeleton, in the order of its channels, which the animator hands the values of its pose in every update.
        std::shared_ptr<const std::vector<animation::AnimationPlugin::Track>> tracks{};

        // The blend with its parameter and what it asks its blend node, which a new blend makes.
        std::optional<Animator2D::Blend> blend{};
        math::Vec2 blendParameter{};
        std::shared_ptr<Blending> blending{};

        // The clips of the blend trees that a state graph player blends over the clip of the animator, which take the share `treeWeight` of the pose together, with the weights of each bone that the clips sum up in an update and the shares they take, which every update reuses.
        std::vector<std::unique_ptr<TreeLeaf>> treeLeaves{};
        float treeWeight = 0.0F;
        std::vector<float> treeTotals{};
        std::vector<float> treeShares{};

        // The skeleton modifiers, which the first call that needs them makes, so an animator without one pays nothing.
        std::shared_ptr<ModifierStack2D> modifiers{};

        // The pose before a crossfade and the blend of the clips that fade out, which every crossfade reuses, so an update allocates nothing once they have grown.
        Pose2D::Snapshot before{};
        Pose2D::Snapshot faded{};

        // What the last update posed the pose from, and the revision that it left the pose at, or nothing for a pose that the next update poses in any case. An animator whose clips rest poses again only what somebody changed since.
        struct Posed {
            std::uint64_t source = 0;
            std::uint64_t revision = 0;

            [[nodiscard]] bool operator==(const Posed&) const noexcept = default;
        };
        std::optional<Posed> posed{};

        static void describe(core::TypeBuilder<Entry>& type);

        // The skeleton modifiers of the animator, made the first time it is asked for.
        [[nodiscard]] ModifierStack2D& takeModifiers();

        // Tells what outlives the animator, its listeners, its blend and its modifiers, that it is gone.
        void leave() const noexcept;

        // The name of the clip that plays, which plays from its start once the skeleton holds a clip of that name, or stops the animator while it holds none.
        [[nodiscard]] const std::string& getClip() const noexcept {
            return clip;
        }
        void setClip(std::string value);

        // Plays the clip of the name from its start, also the one that plays already.
        void startClip(std::string value);

        // How the playing clip plays, or how the next clip starts while none plays, with the errors of `ClipPlayer2D`.
        [[nodiscard]] float getTime() const noexcept;
        void setTime(float value);
        [[nodiscard]] float getSpeed() const noexcept;
        void setSpeed(float value);
        [[nodiscard]] animation::Loop getLoop() const noexcept;
        void setLoop(animation::Loop value) noexcept;
        [[nodiscard]] bool isPaused() const noexcept;
        void setPaused(bool value) noexcept;
        [[nodiscard]] bool isHolding() const noexcept {
            return holding;
        }
        void setHolding(bool value) noexcept {
            holding = value;
        }

        // Whether the skeleton holds a clip of the name.
        [[nodiscard]] bool hasClip(std::string_view name) const noexcept;

        // Starts the clip that the animator names when its skeleton holds a clip of that name, or stops playing without one. It ends a crossfade.
        void start();

        // Plays the clip of the name from its start, as `startClip` does, while the clip that played fades out as the fade says, or at once for zero seconds or no clip that played.
        void crossFade(std::string name, const animation::StateGraph::Fade& fade);

        // Gives the animator a skeleton, with a new pose at its rest and the tracks of its channels, or takes it away for null, and starts its clip and the clips of its layers again, unless `askRests` returns nothing, with the errors of `Animator2D::setSkeleton`.
        void setSkeleton(std::shared_ptr<const Skeleton2D> value);

        // Sets the blend or takes it away, with the errors of `Animator2D::setBlend`.
        void setBlend(std::optional<Animator2D::Blend> value);

        // Queues the value of each target of the tracks in the pose. Throws `std::logic_error` for a track that left its registry.
        void queueTracks() const;

        // Asks the tracks for the rest of each channel of a skeleton, in the order of its channels, before anything of the animator changes. Returns nothing when a plugin ended the animator or gave it another skeleton while it answered, after which the caller leaves the animator alone, since it may be gone.
        [[nodiscard]] std::optional<std::vector<math::Vec4>> askRests(const Skeleton2D& asked, const std::vector<animation::AnimationPlugin::Track>& channelTracks) const;

        // Adds a layer and starts its clip, with the errors of `Animator2D::addLayer`.
        void addLayer(std::string_view name, const Animator2D::Layer& settings);

        // The mask that the settings of a layer name for a skeleton, which is empty without a skeleton or for settings without a mask. Throws `std::invalid_argument` for a mask that the skeleton refuses.
        [[nodiscard]] BoneMask2D makeMask(std::string_view layer, const Animator2D::Layer& settings, const std::shared_ptr<const Skeleton2D>& masked) const;

        // Starts the clip that the layer names when the skeleton holds it, or stops the layer without that clip. It ends a crossfade of the layer.
        void startLayer(Layer& layer);

        // Plays the clip of the name on the layer from its start, while the clip of the layer fades out over the seconds, as `crossFade` does for the clip of the animator.
        void crossFadeLayer(Layer& layer, std::string name, const animation::StateGraph::Fade& fade);

        // The layer of the name, or null.
        [[nodiscard]] Layer* findLayer(std::string_view name) noexcept;

        // The layer of the name. Throws `std::invalid_argument` for a name of no layer.
        [[nodiscard]] Layer& getLayer(std::string_view name);

        // Whether a clip of the animator or of a layer plays.
        [[nodiscard]] bool isPlaying() const noexcept;

        // Whether the time of the animator stands still, for its clip, the clips of its layers and the fades.
        [[nodiscard]] bool isHeld() const noexcept;
        [[nodiscard]] bool isChangingSpeed() const noexcept;
        void advanceSpeed(float step);

        // Moves the clips, their crossfades and the weights of the layers by the time, and queues the events that the playing clips passed.
        void advance(float deltaSeconds);

        // Poses the pose from the rest pose, the clip of the animator and the layers in order, computes its world transforms and queues the values of the tracks.
        void sample();

        // Queues the events that a player passed in its last move and the end of its clip when it completes.
        void queuePassed(const ClipPlayer2D& played, bool shows, bool completes);

        // Takes back the clips of the blend trees of a state whose clips and masks the caller checked, and lets go of the clips that the state does not hold.
        void restoreTree(const Animator2D::State& state);

        // Moves a clip and its crossfade by the time, or to the share of a pass of the leader for a layer that syncs, queuing the events that the playing clip passed.
        void advancePlayback(Playback& played, float step, const ClipPlayer2D* leader, bool shows);

        // Mixes a clip with its crossfade over the pose, or adds both by their shares of the fade for an additive layer, unless it played once to its end without holding its last pose.
        void samplePlayback(const Playback& played, float weight, const BoneMask2D& mask, bool holds, animation::LayerMode mode);

        // Shows the clips of blend trees on the animator by the weights of the leaves, which take the share `weight` of the pose together, as `animation::StateGraphPlayer::Target::blend` says. A clip that shows again after an update without it plays from its start, or from its end at a negative speed. Throws `std::invalid_argument` for a clip that the skeleton lacks, an animator without a skeleton and a mask that names a bone the skeleton lacks.
        void blendLeaves(std::span<const animation::BlendTree::Leaf> leaves, float weight);

        // Whether a clip of a blend tree shows.
        [[nodiscard]] bool showsTree() const noexcept;

        // The clip of a blend tree of the key that plays the clip of the name with the mask, or null for no mask, which it makes when the key names none or another one, with the errors of `blendLeaves`.
        TreeLeaf& takeTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask);

        // Makes the clip of a blend tree of the key with its player and the mask for the skeleton, with the errors of `blendLeaves`.
        TreeLeaf& addTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* names);

        // Links each clip of a tree that keeps step in a group to the heaviest clip of its group, which alone reports the events of the group.
        void linkLeaders();

        // Throws `std::invalid_argument` for a mask of a blend tree that names a bone the skeleton lacks.
        void checkTreeMask(const Skeleton2D& checked, const animation::BlendTree::Mask& names) const;

        // Moves the clips of the blend trees that show by the time, each clip that follows another to the share of a pass of that clip, and queues the events of the clips that report them.
        void advanceTree(float step);

        // Everything that the pose of an update comes from: the clips that show, their times and their parts of the pose, and the place of the pose. The masks and the skeleton take away `posed` as they change.
        [[nodiscard]] std::uint64_t computePoseSource() const noexcept;

        // Mixes the clips of the blend trees that show over the pose, each part by its weight over the sum of the weights of the clips before it and of the clip under the trees, then adds the clips that add by their weights.
        void sampleTree();

        // The state of the animator for the snapshots, with the errors of `Animator2D::restore`.
        void save(Animator2D::State& state) const;
        void restore(const Animator2D::State& state);
        [[nodiscard]] std::uint64_t computeStateHash() const noexcept;

        // Throws `std::invalid_argument` for a saved clip or clip that fades out that the skeleton lacks.
        void requireSavedClips(const std::string& played, const Animator2D::State::Playback& saved) const;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const AnimatorComponent2D& animatorType, std::shared_ptr<Queue> events) noexcept : ComponentPool(animatorType), queue(std::move(events)), animation(animatorType.animation) {}
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return entries[index].get();
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return entries[index].get();
        }
        void copy(std::size_t index, const nodes::Node& node) override;
        void gatherQuestions(nodes::Phase phase, const Batch& batch) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // Whether an animator whose node is on plays a clip that moves, crossfades, fades the weight of a layer or holds a modifier that fades or moves by itself.
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return *entries[index];
        }

      private:
        std::shared_ptr<Queue> queue;
        const animation::AnimationPlugin& animation;
        std::vector<std::unique_ptr<Entry>> entries;
    };

    // The pool and the state of the animator of a component.
    struct Target {
        Pool& pool;
        Entry& entry;
    };

    // Registers the values of an animator in the types of the engine, whose animators find the tracks and the blend nodes of plugins in the animation plugin.
    AnimatorComponent2D(core::TypeRegistry& types, const animation::AnimationPlugin& animationPlugin);

    // Finds the animator of a component of this type, with the errors of `nodes::ComponentStore::locate`.
    [[nodiscard]] static Target find(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "animator2d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<animation::AnimatorEvent>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

    // Asks the blend nodes of the animators that play for the weights of their layers, before any animator moves. A blend node that fails keeps no other from its weights, and the first failure is thrown once they all answered.
    void startPhase(nodes::Phase phase, float seconds) const override;

    // Hands the tracks of plugins the values that the animators of every tree posed in the phase, once no animator moves. A track that fails keeps no other from its value, and the first failure is thrown once they all took theirs.
    void finishPhase(nodes::Phase phase, float seconds) const override;

    // Runs the listeners of the events that the animators of every tree passed since the last delivery, in the order they passed them.
    void deliverEvents() const;

    // Runs the skeleton modifiers of the animators that updated since the last run, each over the pose that the clips wrote. A modifier that throws leaves the pose of its animator as the clips wrote it, and the run throws its error once every other animator moved.
    void applyModifiers() const;

  private:
    // Asks a blend node and gives the layers of its animator the weights. Throws `std::logic_error` for a blend node that left its registry and for a weight outside 0 to 1.
    static void runBlend(Blending& blending, float deltaSeconds);

    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    std::shared_ptr<Queue> queue = std::make_shared<Queue>();
    const animation::AnimationPlugin& animation;
};

} // namespace haylen::animation2d
