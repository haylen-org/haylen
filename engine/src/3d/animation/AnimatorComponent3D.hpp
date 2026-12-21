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

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::animation3d {

// The `animator` component type of 3D nodes. Each animator holds the clips that the app gives it, plays one of them by name in the update phase, writes the tracks of the bones of its skeleton into its pose and the tracks of the nodes of its subtree into those nodes, and keeps the events it passes for `deliverEvents`, which runs the listeners outside the phase.
class AnimatorComponent3D final : public nodes3d::ComponentType3D {
  public:
    // The listeners of one animator, which outlive it while an event for them waits, and which hear nothing once it is gone.
    struct Listeners {
        core::Signal<const Clip3D::Event&> eventFired;
        core::Signal<> completed;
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

    // One layer of an animator: its settings, the weight it fades to at a rate of weight per second, the player of its clip and the tracks of the bones of its mask.
    struct Layer {
        std::string name{};
        Animator3D::Layer settings{};
        float target = 0.0F;
        float rate = 0.0F;
        std::unique_ptr<ClipPlayer3D> player{};
        std::vector<BoneTrack> boneTracks{};
    };

    // One animator: its clips, the clip it plays or waits for, how it plays, its skeleton with the pose, and the tracks bound to bones and to nodes of its subtree.
    struct Animator {
        nodes3d::Node3D node{};
        std::vector<std::shared_ptr<const Clip3D>> clips{};
        std::string clip{};
        ClipPlayer3D::Options options{};
        std::unique_ptr<ClipPlayer3D> player{};
        std::shared_ptr<const Skeleton3D> skeleton{};
        std::optional<Pose3D> pose{};
        std::vector<BoneTrack> boneTracks{};
        std::vector<NodeTrack> nodeTracks{};
        std::vector<Layer> layers{};
        std::shared_ptr<Listeners> listeners = std::make_shared<Listeners>();
    };

    // An event that an update passed, or the end of a clip that plays once when `event` is null, waiting for the listeners.
    struct Pending {
        std::shared_ptr<Listeners> listeners{};
        std::shared_ptr<const Clip3D> clip{};
        const Clip3D::Event* event = nullptr;
    };

    // The events that the pools of every tree keep until `deliverEvents`, and the list that a delivery walks, which the next one reuses.
    struct Queue {
        std::vector<Pending> pending;
        std::vector<Pending> delivering;
    };

    class Pool final : public nodes3d::ComponentPool3D {
      public:
        explicit Pool(std::shared_ptr<Queue> events) noexcept : queue(std::move(events)) {}
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        void add(const nodes3d::Node3D& node, const core::Json& options) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Json get(std::size_t index, std::string_view property) const override;
        void set(std::size_t index, std::string_view property, const core::Json& value) override;
        [[nodiscard]] core::Json save(std::size_t index) const override;
        void copy(std::size_t index, const nodes3d::Node3D& node) override;
        void run(Phase phase, const Batch& batch) override;

        // Whether an animator whose node is on plays a clip that moves: not paused, not at the end of a clip that plays once, and at a speed.
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] Animator& at(std::size_t index) noexcept {
            return *animators[index];
        }

        // The clip of the name among the clips of the animator, or null.
        [[nodiscard]] static std::shared_ptr<const Clip3D> findClip(const Animator& animator, std::string_view name) noexcept;

        // Starts the clip that the animator names when it holds a clip of that name, binds its tracks and connects its events, or stops playing without one.
        void start(Animator& animator);

        // Plays the clip of the name from its start, or stops for an empty name. Throws `std::invalid_argument` for a name that no clip of the animator has.
        void setClip(Animator& animator, std::string_view name);

        // Gives the animator a skeleton, with a pose at its rest, or takes it away for null, and binds the tracks again.
        static void setSkeleton(Animator& animator, std::shared_ptr<const Skeleton3D> skeleton);

        // Change the playing clip, or what the next clip starts with while none plays, with the errors of `ClipPlayer3D`.
        static void setTime(Animator& animator, float value);
        static void setSpeed(Animator& animator, float value);
        static void setLoop(Animator& animator, ClipPlayer3D::Loop value) noexcept;
        static void setPaused(Animator& animator, bool value) noexcept;

        // Binds the tracks of the playing clip to the bones of the skeleton by their names, and the others to the nodes of the subtree of the animator by their names.
        static void bind(Animator& animator);

        // Adds a layer and starts its clip, with the errors of `Animator3D::addLayer`.
        void addLayer(Animator& animator, std::string_view name, const Animator3D::Layer& settings);

        // Starts the clip that the layer names when the animator holds it, binds the tracks of the bones of its mask and connects its events, or stops the layer without that clip.
        void startLayer(Animator& animator, Layer& layer);

        // The layer of the name, or null.
        [[nodiscard]] static Layer* findLayer(Animator& animator, std::string_view name) noexcept;

        // The layer of the name. Throws `std::invalid_argument` for a name of no layer.
        [[nodiscard]] static Layer& getLayer(Animator& animator, std::string_view name);

      private:
        [[nodiscard]] static std::optional<Part> partOf(const Track3D& track) noexcept;
        static void connect(Queue& events, const Animator& animator, ClipPlayer3D& player);
        static void bindLayer(const Animator& animator, Layer& layer);
        static void checkMask(const Skeleton3D* skeleton, const Animator& animator, std::string_view layer, const Animator3D::Layer& settings);
        [[nodiscard]] static bool isHeld(const Animator& animator) noexcept;
        static void advanceLayers(Animator& animator, float deltaSeconds);
        static void writeLayers(Animator& animator);
        [[nodiscard]] static core::Json read(const Animator& animator, std::string_view property);
        static void write(Animator& animator, std::string_view property, const core::Json& value);
        [[nodiscard]] static std::string unknown(std::string_view property);
        static void writeBones(Animator& animator);
        static void writeNodes(const Animator& animator);
        [[nodiscard]] static nodes3d::Node3D findNode(const nodes3d::Node3D& root, std::string_view name);

        std::shared_ptr<Queue> queue;
        std::vector<std::unique_ptr<Animator>> animators;
    };

    // The pool and the state of the animator of a component.
    struct Target {
        Pool& pool;
        Animator& animator;
    };

    AnimatorComponent3D();

    // Finds the animator of a component of this type, with the errors of `ComponentStore3D::locate`.
    [[nodiscard]] static Target find(const nodes3d::Component3D& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "animator";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const Property> getProperties() const noexcept override {
        return properties;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

    // Runs the listeners of the events that the animators of every tree passed since the last delivery, in the order they passed them.
    void deliverEvents() const;

  private:
    static constexpr std::array<Phase, 1> kPhases{Phase::Update};

    std::array<Property, 5> properties;
    std::shared_ptr<Queue> queue = std::make_shared<Queue>();
};

} // namespace haylen::animation3d
