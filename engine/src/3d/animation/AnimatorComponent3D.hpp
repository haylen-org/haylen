#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/RootMotion3D.hpp"
#include "animation/AnimatorEvent.hpp"
#include "animation/LeavingClips.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/FadeProgress.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation3d {

// The `animator3d` component type of 3D nodes. Each animator holds the clips that the app gives it, plays one of them by name in the update phase, writes the tracks of the bones of its skeleton into its pose and the tracks of the nodes of its subtree into those nodes, hands the tracks of plugins their values, and keeps the events it passes for `deliverEvents`, which runs the listeners outside the phase. The values of the properties and of the tracks of plugins wait until every animator of every tree moved, since a property may belong to an animator and a track of a plugin may change one. The clips of many animators move and pose on the job system, while the blend nodes, the nodes and the tracks of plugins take their values on the frame thread, and animators that pose one skeleton with one clip at one time share one pose of it. The tracks and the blend nodes of plugins come from `animation::AnimationPlugin`.
class AnimatorComponent3D final : public nodes::ComponentType {
  public:
    // The listeners of one animator, which outlive it while an event for them waits, and which hear nothing once it is gone.
    struct Listeners {
        core::Signal<const animation::Event&> eventFired;
        core::Signal<const animation::Event&> completed;
        bool alive = true;
    };

    // The part of a node or a bone that a track writes.
    enum class Part : std::uint8_t {
        Position,
        Rotation,
        Scale,
    };

    // A track that moves a bone, with the share of the bone in the mask of its layer.
    struct BoneTrack {
        std::size_t offset = 0;
        std::size_t bone = 0;
        Part part = Part::Position;
        float share = 1.0F;
    };

    struct NodeTrack {
        std::size_t offset = 0;
        nodes3d::Node3D node{};
        Part part = Part::Position;
    };

    // A track of the weights of the morph targets of a node, with the place of the weights of that node among the weights that the animator mixes.
    struct WeightsTrack {
        std::size_t offset = 0;
        std::size_t count = 0;
        nodes3d::Node3D node{};
        std::size_t slot = 0;
    };

    // A boolean track of the playing clip whose property is `visible`, which shows and hides a node of the subtree of the animator by steps, so a crossfade never mixes it.
    struct VisibilityTrack {
        std::size_t offset = 0;
        nodes3d::Node3D node{};
    };

    // The weights of the morph targets of one node as of the last update, summed from the playing clip and the clips that fade out by their parts of the pose.
    struct MorphWeights {
        nodes3d::Node3D node{};
        std::vector<float> weights{};
    };

    // A track whose property names a property of a component of a node of the subtree of the animator as `<component>.<property>`, such as `mesh3d.tint`, found once when the clip starts through the type of the values of the component, so the writes of an update look up no name and allocate nothing, besides a text, which the animator writes only when its key changes. The tracks of one component stand together, so the component takes their values at once, and a limited track names the smallest or the largest value of its property.
    struct PropertyTrack {
        std::size_t offset = 0;
        Track3D::Type type = Track3D::Type::Number;
        nodes::Component component{};
        const core::TypeDescriptor::Property* property = nullptr;
        bool limited = false;
        std::span<const std::string> strings{};
        std::optional<std::size_t> writtenString{};
    };

    // A track of a clip whose property names a track of a plugin, with the count of its numbers, the rest of its target that the plugin reported when the clip started, the track for the same target in each clip that fades out, whose value the crossfade mixes in, and whether a clip that came after this one keys the target too, whose track then carries the value of both.
    struct PluginTrack {
        std::size_t offset = 0;
        std::size_t components = 0;
        std::string target{};
        animation::AnimationPlugin::Track track{};
        math::Vec4 rest{};
        std::vector<std::optional<std::size_t>> matches{};
        bool covered = false;
    };

    // The tracks of plugins of a clip that starts and of each clip that starts to fade out under it, each with the rest that its plugin told, before the animator plays any of them.
    struct AskedTracks {
        std::vector<std::shared_ptr<PluginTrack>> entering{};
        std::vector<std::vector<std::shared_ptr<PluginTrack>>> leaving{};
    };

    // A clip that fades out, which plays on without reporting its events and gives way to the clip after it over the fade, following the share of a pass of that clip when the fade syncs, with its tracks bound to bones, nodes, morph targets and properties, the parts of the bones that only a clip after it keys, which it holds at their rest, and its root bone.
    struct LeavingClip {
        std::unique_ptr<ClipPlayer3D> player{};
        animation::FadeProgress progress{};
        std::vector<BoneTrack> boneTracks{};
        std::vector<BoneTrack> restTracks{};
        std::vector<NodeTrack> nodeTracks{};
        std::vector<std::shared_ptr<PluginTrack>> pluginTracks{};
        std::vector<WeightsTrack> weightsTracks{};
        std::vector<PropertyTrack> propertyTracks{};
        RootMotion3D::Binding root{};
    };

    // A value that an update of an animator keyed for a property of a component, moved from the value that the property holds toward it by a share below 1, waiting until every animator moved.
    struct PropertyValue {
        std::shared_ptr<Listeners> listeners{};
        nodes::Component component{};
        const core::TypeDescriptor::Property* property = nullptr;
        core::Variant value{};
        float share = 1.0F;
        bool limited = false;
    };

    // A value that an update of an animator keyed for a target of a track of a plugin, or the rest of a target whose clip stopped, waiting until every animator moved.
    struct TrackValue {
        std::shared_ptr<Listeners> listeners{};
        nodes3d::Node3D node{};
        std::shared_ptr<const PluginTrack> track{};
        math::Vec4 value{};
    };

    // An event that an update passed, or the end of a clip that plays once when `event` is null, waiting for the listeners.
    struct Pending {
        std::shared_ptr<Listeners> listeners{};
        std::shared_ptr<const Clip3D> clip{};
        const animation::Event* event = nullptr;

        // The time a clip that plays once ended at, for a pending end without an event.
        float time = 0.0F;
    };

    struct Animator;

    // A skeleton modifier of an animator with its weight, which fades to its target weight at a rate of weight per second.
    struct Modifier {
        std::string name{};
        std::shared_ptr<SkeletonModifier3D> modifier{};
        float weight = 1.0F;
        float target = 1.0F;
        float rate = 0.0F;
    };

    // The skeleton modifiers of an animator, which the 3D animation plugin runs on the frame thread after the update phase, since a modifier reads nodes and may run Lua, which no pool runs. The modifiers move a pose of their own, which takes the pose that the clips wrote, or that they wrote in an update before when the clips wrote none, so the modifiers never build on what they wrote, and which reaches the animator once they all ran while the animator lives. The animator is null once it is gone.
    struct Modifiers {
        struct Running {
            std::shared_ptr<SkeletonModifier3D> modifier{};
            float weight = 0.0F;
        };

        Animator* animator = nullptr;
        std::vector<Modifier> entries{};
        std::optional<Pose3D> pose{};
        std::vector<math::Transform3D> clipped{};
        std::vector<math::Transform3D> before{};
        std::vector<math::Transform3D> model{};
        std::vector<Running> running{};
        float deltaSeconds = 0.0F;
        bool written = false;
        bool moving = false;

        // Whether the node of the animator was off or scaled to nothing, after which the modifiers start from the pose as it is, wherever the node stands then.
        bool rested = false;
    };

    // What an animator asks its blend node: the blend node, and the weights of the layers that it writes through a view of them, which the blend makes once. A blend node may run code of the app, so the animators ask in `startPhase`, before any pool walks its animators. The animator is null once it is gone or holds another blend.
    struct Blending {
        Animator* animator = nullptr;
        animation::AnimationPlugin::BlendNode node{};
        std::vector<float> weights{};
        varn::dataview::DataView view{};
    };

    // What the pools of every tree keep for the 3D animation plugin around the update phase: the blends that ask their blend nodes before it, the values of properties and of tracks of plugins until the phase ends and the events until `deliverEvents`, each with the list that a delivery walks, the limited properties of the component that takes its values, and the modifiers of the animators that updated until `applyModifiers`, with the list that it walks, each of which the next one reuses.
    struct Queue {
        std::vector<std::shared_ptr<Blending>> blends;
        std::vector<PropertyValue> propertyValues;
        std::vector<PropertyValue> writingProperties;
        std::vector<const core::TypeDescriptor::Property*> limitedProperties;
        std::vector<TrackValue> trackValues;
        std::vector<TrackValue> writingTracks;
        std::vector<Pending> pending;
        std::vector<Pending> delivering;
        std::vector<std::shared_ptr<Modifiers>> modified;
        std::vector<std::shared_ptr<Modifiers>> modifying;
    };

    // One layer of an animator: its settings, the weight it fades to at a rate of weight per second, the player of its clip and the tracks of the bones of its mask.
    struct Layer {
        std::string name{};
        Animator3D::Layer settings{};
        float target = 0.0F;
        float rate = 0.0F;
        std::unique_ptr<ClipPlayer3D> player{};
        std::vector<BoneTrack> boneTracks{};

        // The tracks of the root bone in the clip of the layer and the share of the bone in its mask.
        RootMotion3D::Binding root{};
        float rootShare = 0.0F;
    };

    // A clip of a blend tree that a state graph player blends on an animator, found again by the key of its leaf: the player of its clip, its mask with the tracks of the bones that the mask moves and the root bone of its clip, its weight, whether it adds to the pose, shows in this update and the update before and reports its events, its group, and the clip of the group whose share of a pass it follows, which is null for the heaviest clip of a group and a clip of no group.
    struct TreeLeaf {
        std::uint64_t key = 0;
        std::unique_ptr<ClipPlayer3D> player{};
        animation::BlendTree::Mask mask{};
        std::vector<BoneTrack> boneTracks{};
        RootMotion3D::Binding root{};
        float rootShare = 0.0F;
        float weight = 0.0F;
        bool additive = false;
        bool shows = false;
        bool showed = false;
        bool reports = false;
        std::optional<std::size_t> group{};
        const TreeLeaf* leader = nullptr;
    };

    // One animator, which is the values of its component: its clips, the clip it plays or waits for, how it plays, its skeleton with the pose, the tracks bound to bones, to nodes of its subtree and to the tracks of plugins, and its blend.
    struct Animator {
        nodes3d::Node3D node{};
        const animation::AnimationPlugin* animation = nullptr;
        std::vector<std::shared_ptr<const Clip3D>> clips{};
        std::string clip{};
        ClipPlayer3D::Options options{};
        bool holding = true;
        std::unique_ptr<ClipPlayer3D> player{};

        // How many times a clip started or stopped, by which a start that asks the tracks of plugins for their rests tells that another one took its place.
        std::uint64_t starts = 0;

        // The speed that a change of speed moves to, at a rate of speed per second, which is zero while the speed holds.
        float speedTarget = 1.0F;
        float speedRate = 0.0F;
        std::shared_ptr<const Skeleton3D> skeleton{};
        std::optional<Pose3D> pose{};

        // What the clips wrote into the pose last, as `computePoseHash` tells it, or nothing for a pose that the next update writes in any case, and whether this update writes it.
        std::optional<std::uint64_t> posed{};
        bool posing = false;
        std::vector<BoneTrack> boneTracks{};
        std::vector<NodeTrack> nodeTracks{};
        std::vector<std::shared_ptr<PluginTrack>> pluginTracks{};
        std::vector<WeightsTrack> weightsTracks{};
        std::vector<PropertyTrack> propertyTracks{};
        std::vector<VisibilityTrack> visibilityTracks{};
        std::vector<MorphWeights> morphWeights{};
        std::vector<Layer> layers{};
        std::shared_ptr<Listeners> listeners = std::make_shared<Listeners>();

        // The events that the clips passed in the update, which the pool hands the queue in the order of its animators once they all moved, so the clips move on the job system.
        std::vector<Pending> passed{};

        // The clips that the playing clip takes over from in a crossfade.
        animation::LeavingClips<LeavingClip> leaving{};

        // The tracks of plugins of the clips that stopped playing, whose targets go back to their rest in the next update unless a clip that plays keys them.
        std::vector<std::shared_ptr<PluginTrack>> restingPluginTracks{};

        // The blend with its parameter and what it asks its blend node, which a new blend makes.
        std::optional<Animator3D::Blend> blend{};
        math::Vec2 blendParameter{};
        std::shared_ptr<Blending> blending{};

        // The clips of the blend trees that a state graph player blends over the clip of the animator, which the leaves take the share `treeWeight` of together, and the weights of each part of each bone that the leaves sum up in an update, which every update reuses.
        std::vector<std::unique_ptr<TreeLeaf>> treeLeaves{};
        float treeWeight = 0.0F;
        std::vector<float> treeTotals{};

        // The skeleton modifiers, which the first modifier makes.
        std::shared_ptr<Modifiers> modifiers{};

        // The root motion that the app set, the measure of it while the animator has a skeleton, the tracks of the root bone in the playing clip, and the motion of the last update.
        std::optional<Animator3D::RootMotion> rootMotion{};
        std::optional<RootMotion3D> root{};
        RootMotion3D::Binding rootClip{};
        Animator3D::RootDelta rootDelta{};

        static void describe(core::TypeBuilder<Animator>& type);

        // Tells what outlives the animator, its listeners, its modifiers and its blend, that it is gone.
        void leave() const noexcept;

        // The name of the clip that plays, which plays from its start once the animator holds a clip of that name, or stops the animator while it holds none.
        [[nodiscard]] const std::string& getClip() const noexcept {
            return clip;
        }
        void setClip(std::string value);

        // How the playing clip plays, or how the next clip starts while none plays, with the errors of `ClipPlayer3D`.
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

        // The clip of the name among the clips of the animator, or null.
        [[nodiscard]] std::shared_ptr<const Clip3D> findClip(std::string_view name) const noexcept;

        // Checks the tracks of the clip that starts and of the clips that start to fade out, null for none, and asks the plugins for the rest of each target that they key. Nothing of the animator changes meanwhile. Returns nothing when a plugin ended the animator, started or stopped a clip or took one of the clips away while it answered, after which the caller leaves the animator alone, since it may be gone. Throws `std::invalid_argument` as `checkTracks` and `checkProperties` do.
        [[nodiscard]] std::optional<AskedTracks> askTracks(const std::shared_ptr<const Clip3D>& entering, std::span<const std::shared_ptr<const Clip3D>> sources) const;

        // The tracks of plugins that the clip keys, whose rests nobody told yet.
        [[nodiscard]] std::vector<std::shared_ptr<PluginTrack>> findPluginTracks(const Clip3D& played) const;

        // Starts the clip that the animator names when it holds a clip of that name, or stops playing without one. It ends a crossfade.
        void start();

        // Plays the clip from its start with the tracks of plugins that `askTracks` returned, binds its other tracks and connects its events, or stops playing for null. It ends a crossfade.
        void play(std::shared_ptr<const Clip3D> playing, std::vector<std::shared_ptr<PluginTrack>> tracks);

        // Plays the clip of the name, as `setClip` does, while the clip that played fades out with those that fade out already, or the clip that the crossfade names alone, or at once for zero seconds or no clip that played. The crossfade that goes on between the same two clips moves to the times instead. The clips and the times were checked before. Returns false when `askTracks` returned nothing, after which the animator may be gone.
        [[nodiscard]] bool crossfade(std::string_view name, const Animator3D::Crossfade& with);

        // Gives the animator a skeleton, with a pose at its rest, or takes it away for null, and binds the tracks again.
        void setSkeleton(std::shared_ptr<const Skeleton3D> value);

        // Binds the tracks of the playing clip, and of the clips that fade out, to the bones of the skeleton by their names, the others that move a transform or the weights of morph targets, and those of the playing clip that show or hide a node, to the nodes of the subtree of the animator by their names, and those whose property names a property of a component of a node of the subtree to that property. The tracks of plugins stay as `askTracks` found them. Throws `std::invalid_argument` as `bindProperty` does.
        void bind();
        void bindVisibility(const Clip3D& played);
        void bindTracks(const Clip3D& played, std::vector<BoneTrack>& bones, std::vector<NodeTrack>& nodes, std::vector<WeightsTrack>& weights, std::vector<PropertyTrack>& properties) const;

        // The property of a component that a track names as `<component>.<property>`, or nothing for a track whose target names no node of the subtree or whose node holds no component of that name, which keeps a value that the app reads. Throws `std::invalid_argument` for a property that the component lacks, or that keys of the type of the track cannot write.
        [[nodiscard]] std::optional<PropertyTrack> bindProperty(const Clip3D& played, const Track3D& track, std::size_t offset) const;

        // Throws `std::invalid_argument` for a track of a plugin that the clip keys with other values than one to four numbers.
        void checkTracks(const Clip3D& played) const;

        // Throws `std::invalid_argument` as `bindProperty` does for a track of the clip that names a property of a component of the subtree, before the clip starts to play.
        void checkProperties(const Clip3D& played) const;

        // Brings the tracks of the playing clip and of the clips that fade out together after any of them came or left: the tracks of plugins for one target, the parts of the bones that a clip leaves at their rest and the weights of the morph targets of each node.
        void matchClips();
        void matchPluginTracks();

        // Finds the track for the same target in each clip that fades out, and marks those of the clips before the one of the index `older` as covered.
        void matchPluginTrack(PluginTrack& track, std::size_t older) const;
        void matchBones();

        // Gives every node that a track of weights of the playing clip or of a clip that fades out keys its weights, for as many morph targets as its longest track.
        void gatherWeights();

        // The weights of the morph targets of the node as of the last update, or null for a node that no track of weights keys.
        [[nodiscard]] const MorphWeights* findMorphWeights(const nodes3d::Node3D& target) const noexcept;

        // Sets the blend or takes it away, with the errors of `Animator3D::setBlend`.
        void setBlend(std::optional<Animator3D::Blend> value);

        // Sets the root motion or takes it away, with the errors of `Animator3D::setRootMotion`.
        void setRootMotion(std::optional<Animator3D::RootMotion> value);

        // Keeps where the root bone of every clip stands before the clips move.
        void captureRoot();

        // Measures the motion of the root bone of the update, blended as the pose blends the clips, and moves the node by it unless the app takes it.
        void moveRoot(float deltaSeconds);

        // Queues the value of each target of the tracks of plugins, from the playing clip and the clips that fade out by their parts of the pose, with the rest of the target for a clip that leaves it unkeyed. Throws `std::logic_error` for a track that left its registry.
        void queueTracks(Queue& waiting) const;

        // Queues the rest of the targets of the clips that stopped, except the targets that a clip that plays keys.
        void queueRests(Queue& waiting);

        // Moves the tracks of plugins of a clip that stops playing to the tracks that go back to their rest.
        void leaveTracks(std::vector<std::shared_ptr<PluginTrack>>& tracks);

        // Takes the leaves of the blend trees of a state graph player for the next updates, playing each clip of a leaf that did not show in the update before from its start or from where the leaf seeks, and lets go of the clip of the animator once the leaves take the whole weight. Throws `std::invalid_argument` for a clip that the animator lacks and a mask that names a bone that the skeleton lacks.
        void blendLeaves(std::span<const animation::BlendTree::Leaf> leaves, float weight);

        // Whether a clip of a blend tree shows.
        [[nodiscard]] bool showsTree() const noexcept;

        // The clip of a blend tree of the key that plays the clip of the name with the mask, or null for no mask, which it makes when the key names none or another one, with the errors of `blendLeaves`.
        TreeLeaf& takeTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask);

        // Makes the clip of a blend tree of the key with its player, which reports its events while the clip reports them, with the errors of `blendLeaves`.
        TreeLeaf& addTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask);

        // Ends the clips of blend trees that play the clip, so none of them goes on with a clip that left the animator.
        void dropTreeLeaves(const Clip3D& played);

        // Points every clip of a group at the heaviest clip of its group, which alone reports its events, with the clips of no group.
        void linkLeaders();

        // Binds the tracks of the bones that the mask of a clip of a blend tree moves, and its root bone.
        void bindTreeLeaf(TreeLeaf& leaf);

        // Throws for a bone of a mask of a blend tree that the skeleton lacks.
        void checkTreeMask(const Skeleton3D* checked, const animation::BlendTree::Mask& mask) const;

        // Adds a skeleton modifier and binds it to the skeleton, with the errors of `Animator3D::addModifier`.
        void addModifier(std::string_view name, std::shared_ptr<SkeletonModifier3D> modifier, float weight);

        // The modifier of the name. Throws `std::invalid_argument` for a name of no modifier.
        [[nodiscard]] Modifier& getModifier(std::string_view name) const;

        // Moves the weights of the modifiers toward their targets by the time.
        void fadeModifiers(float deltaSeconds) const;

        // Whether a modifier fades or still moves the pose by itself.
        [[nodiscard]] bool isModifying() const noexcept;

        // Binds every modifier to the skeleton, and binds them back to the skeleton of the animator when one of them throws, before it throws again.
        void bindModifiers(const Skeleton3D& bound) const;

        // Adds a layer and starts its clip, with the errors of `Animator3D::addLayer`.
        void addLayer(std::string_view name, const Animator3D::Layer& settings);

        // Starts the clip that the layer names when the animator holds it, binds the tracks of the bones of its mask and connects its events, or stops the layer without that clip.
        void startLayer(Layer& layer);

        // The layer of the name, or null.
        [[nodiscard]] Layer* findLayer(std::string_view name) noexcept;

        // The layer of the name. Throws `std::invalid_argument` for a name of no layer.
        [[nodiscard]] Layer& getLayer(std::string_view name);

        // Whether the time of the animator stands still, for its clip and the clips of its layers.
        [[nodiscard]] bool isHeld() const noexcept;

        // Moves the speed of the playing clip toward the speed of a change by the time.
        void advanceSpeed(float deltaSeconds);

        // Moves the clips of the layers and their fades by the time, a layer that syncs to the share of a pass of the clip of the animator.
        void advanceLayers(float deltaSeconds);

        // Moves the clips that fade out and their fades by the time, and lets go of those that no longer show.
        void advanceLeaving(float deltaSeconds);

        // Lets go of the oldest clips that fade out, whose tracks of plugins go back to their rest.
        void dropLeaving(std::size_t count);

        // Moves the clips of the blend trees that show by the time, each clip that follows another to the share of a pass of that clip.
        void advanceTree(float deltaSeconds);

        // Whether a restore of the state makes players of its clips that fade out, given whether the restore starts the clip of the state again.
        [[nodiscard]] bool restartsLeaving(const Animator3D::State& state, bool restarts) const noexcept;

        // Takes back the crossfades of a state whose clips the caller checked, after the player of the clip of the state took back its place, with the tracks of plugins that `askTracks` returned for the clips that start to fade out again.
        void restoreLeaving(const Animator3D::State& state, std::vector<std::vector<std::shared_ptr<PluginTrack>>> tracks);

        // Takes back the clips of the blend trees of a state, after it checked every clip and mask that they name, and lets go of the clips that the state does not hold.
        void restoreTree(const Animator3D::State& state);

        // Moves the clips, their fades and the weights of the layers by the time, which touches nothing but the animator, so animators move on the job system.
        void advance(float deltaSeconds);

        // Finds whether the pose of the update differs from the one before, so an animator whose clips rest, such as a chest that stands open, neither blends its bones nor computes their matrices again. The modifiers move the pose after the clips, so a pose with modifiers starts from its clips in every update.
        void findPosing() noexcept;

        // Everything that the bones of the update come from: the clips that show, their times and their parts of the pose. The tracks, the masks and the skeleton take away `posed` as they change.
        [[nodiscard]] std::uint64_t computePoseHash() const noexcept;

        // Whether the pose of the update holds the playing clip alone, which animators of the same skeleton, clip, time and root motion share.
        [[nodiscard]] bool isShareable() const noexcept;

        // Writes the values of the playing clip, of the clips that fade out and of the layers into the pose, and those of the playing clip and of the clips that fade out into the nodes of the tracks and the weights of their morph targets.
        void writeBones();
        void writeNodes() const;
        void writeWeights();

        // Queues the values of the property tracks of the playing clip and of the clips that fade out, a text only when its key changes.
        void queueProperties(Queue& waiting);

        // Throws for a bone of the mask of a layer that the skeleton lacks.
        void checkMask(const Skeleton3D* checked, std::string_view layer, const Animator3D::Layer& settings) const;

        // Throws for a root motion without a bone, or with a bone that the skeleton lacks.
        void checkRoot(const Skeleton3D* checked, const std::optional<Animator3D::RootMotion>& value) const;

        // Makes the measure of the root motion for the skeleton and binds the root bone of every clip.
        void makeRoot();

        // Binds the root bone of the playing clip and of the clips that fade out.
        void bindRoot();
        void connect(ClipPlayer3D& played);
        void bindLayer(Layer& layer);
        void writeClip();
        void writeTree();
        void writeLayers();
        void writeLeaving();
        static void moveNode(const NodeTrack& track, std::span<const float> sampled, float share);
        void addWeights(std::span<const WeightsTrack> tracks, std::span<const float> sampled, float weight);

        [[nodiscard]] static std::optional<Part> partOf(const Track3D& track) noexcept;

        // The value of a property track from its numbers in the kind of its property, a color of light as the encoded color that properties hold.
        [[nodiscard]] static core::Variant keyedValue(const PropertyTrack& track, const float* value);

        // Moves a value of a property toward another by a share, a rotation along the shorter arc.
        [[nodiscard]] static core::Variant mixValue(const core::Variant& from, const core::Variant& to, float share);

        // Whether keys of the type write a property of the kind: numbers into numbers and integers, each vector, rotation and color into its kind, texts into texts and booleans into booleans.
        [[nodiscard]] static bool writes(Track3D::Type type, core::Variant::Kind kind) noexcept;

        // The count of numbers of a track of a plugin. Throws `std::invalid_argument` for a track whose keys are no numbers.
        [[nodiscard]] static std::size_t componentsOf(const Clip3D& played, const Track3D& track);
        [[nodiscard]] static math::Vec4 valueOf(const PluginTrack& track, std::span<const float> sampled) noexcept;
        void queueTrack(Queue& waiting, const std::shared_ptr<PluginTrack>& track, math::Vec4 value) const;
        [[nodiscard]] static nodes3d::Node3D findNode(const nodes3d::Node3D& root, std::string_view name);
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const AnimatorComponent3D& animatorType, nodes3d::NodeTree3D& tree, std::shared_ptr<Queue> events);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return animators.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return animators[index].get();
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return animators[index].get();
        }
        void copy(std::size_t index, const nodes::Node& node) override;
        void gatherQuestions(nodes::Phase phase, const Batch& batch) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // Whether an animator whose node is on plays a clip that moves: not paused, not at the end of a clip that plays once, and at a speed.
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] Animator& at(std::size_t index) noexcept {
            return *animators[index];
        }

      private:
        // Whether the animator plays a clip, alone, on a layer or in a blend tree, so its update moves it.
        [[nodiscard]] static bool isPlaying(const Animator& animator) noexcept;

        // The animators of a run that share their pose: their key, whose first animator poses the skeleton for the others.
        struct Shared {
            const Skeleton3D* skeleton = nullptr;
            const Clip3D* clip = nullptr;
            float time = 0.0F;
            std::size_t root = 0;
            std::size_t animator = 0;

            // Whether two animators pose the same, whichever animators they are.
            [[nodiscard]] bool posesLike(const Shared& other) const noexcept {
                return skeleton == other.skeleton && clip == other.clip && time == other.time && root == other.root;
            }

            // Orders the keys, and the animators of one key by their places in the pool.
            friend bool operator<(const Shared& lhs, const Shared& rhs) noexcept {
                if (lhs.skeleton != rhs.skeleton) {
                    return std::less<>()(lhs.skeleton, rhs.skeleton);
                }
                if (lhs.clip != rhs.clip) {
                    return std::less<>()(lhs.clip, rhs.clip);
                }
                if (lhs.time != rhs.time) {
                    return lhs.time < rhs.time;
                }
                if (lhs.root != rhs.root) {
                    return lhs.root < rhs.root;
                }
                return lhs.animator < rhs.animator;
            }
        };

        // Runs the body over the moving animators, on the job system once there are enough of them.
        void forEachMoving(core::FunctionRef<void(std::size_t)> body);

        // Finds the animators whose pose another animator of the run already writes, and marks the source of each one.
        void sharePoses();

        std::shared_ptr<Queue> queue;
        const animation::AnimationPlugin& animation;
        core::JobSystem* jobs = nullptr;
        std::vector<std::unique_ptr<Animator>> animators;
        core::Connection shifted;

        // The animators that move in the run, and for each one the animator whose pose it copies, or its own index, which the next run reuses.
        std::vector<std::size_t> moving;
        std::vector<std::size_t> sources;
        std::vector<Shared> shared;
    };

    // The pool and the state of the animator of a component.
    struct Target {
        Pool& pool;
        Animator& animator;
    };

    // The fewest moving animators of a tree that move on the job system, and how many each chunk takes.
    static constexpr std::size_t kParallelAnimators = 16;
    static constexpr std::size_t kParallelGrain = 4;

    // Registers the values of an animator in the types of the engine, whose animators find the tracks and the blend nodes of plugins in the animation plugin and move on the job system, or on the calling thread without one.
    AnimatorComponent3D(core::TypeRegistry& types, const animation::AnimationPlugin& animationPlugin, core::JobSystem* jobSystem);

    // Finds the animator of a component of this type, with the errors of `nodes::ComponentStore::locate`.
    [[nodiscard]] static Target find(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "animator3d";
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

    // Writes the properties and hands the tracks of plugins the values that the animators of every tree keyed in the phase, once no animator moves. A property or a track that fails keeps no other from its value, and the first failure is thrown once they all took theirs.
    void finishPhase(nodes::Phase phase, float seconds) const override;

    // Runs the listeners of the events that the animators of every tree passed since the last delivery, in the order they passed them.
    void deliverEvents() const;

    // Runs the skeleton modifiers of the animators that updated since the last run, each over the pose that the clips wrote and in the surroundings, whose tree each animator sets to its own, and computes the model matrices of their poses again. A modifier that throws leaves the pose of its animator as the clips wrote it, and the run throws its error once every other animator moved.
    void applyModifiers(const ModifierPose3D::Surroundings& around) const;

    // Gives the pose of the animator back as the clips wrote it last, while the animator lives and keeps the skeleton that the modifiers moved.
    static void restoreClipped(const Modifiers& modifiers);

  private:
    // Asks a blend node and gives the layers of its animator the weights. Throws `std::logic_error` for a blend node that left its registry and for a weight outside 0 to 1.
    static void runBlend(Blending& blending, float deltaSeconds);

    void writeProperties(core::FailureList& failures) const;
    void writeTracks(core::FailureList& failures) const;
    // Writes the values that one animator keyed for one component, which then takes them together.
    void writeComponent(std::span<const PropertyValue> batch, core::FailureList& failures) const;
    static void writeProperty(const PropertyValue& written);

    // Runs the modifiers of one animator over a pose of their own and hands that pose to the animator.
    static void runModifiers(Modifiers& modifiers, ModifierPose3D::Surroundings around);
    static void publishModifiers(Modifiers& modifiers);

    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<Queue> queue = std::make_shared<Queue>();
    const animation::AnimationPlugin& animation;
    core::JobSystem* jobs = nullptr;
};

} // namespace haylen::animation3d
