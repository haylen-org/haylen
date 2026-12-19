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

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation3d {

// The `animator` component type of 3D nodes. Each animator holds the clips that the app gives it, plays one of them by name in the update phase, writes the tracks of the bones of its skeleton into its pose and the tracks of the nodes of its subtree into those nodes, and keeps the events it passes for `deliverEvents`, which runs the listeners outside the phase.
class AnimatorComponent3D final : public nodes3d::ComponentType3D {
  public:
    // The settings of an animator, which describe its properties: the clip it plays by name, the time in the clip, how fast and how it plays, and whether it is paused.
    struct Settings {
        std::string clip{};
        float time = 0.0F;
        float speed = 1.0F;
        ClipPlayer3D::Loop loop = ClipPlayer3D::Loop::Loop;
        bool paused = false;

        static void describe(core::TypeBuilder<Settings>& type);
    };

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

    struct BoneTrack {
        std::size_t offset = 0;
        std::size_t bone = 0;
        Part part = Part::Position;
    };

    struct NodeTrack {
        std::size_t offset = 0;
        nodes3d::Node3D node{};
        Part part = Part::Position;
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
        Pool(const AnimatorComponent3D& componentType, std::shared_ptr<Queue> events);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        void add(const nodes3d::Node3D& node, std::span<const Value> values) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const override;
        void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) override;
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

      private:
        [[nodiscard]] static std::optional<Part> partOf(const Track3D& track) noexcept;

        // Writes every property but the clip into the animator, with the checks of the setters.
        void write(Animator& animator, const core::TypeDescriptor::Property& property, const core::Variant& value) const;
        static void writeBones(Animator& animator);
        static void writeNodes(const Animator& animator);
        [[nodiscard]] static nodes3d::Node3D findNode(const nodes3d::Node3D& root, std::string_view name);

        std::shared_ptr<Queue> queue;
        std::vector<std::unique_ptr<Animator>> animators;
        const core::TypeDescriptor::Property& clipProperty;
        const core::TypeDescriptor::Property& timeProperty;
        const core::TypeDescriptor::Property& speedProperty;
        const core::TypeDescriptor::Property& loopProperty;
    };

    // The pool and the state of the animator of a component.
    struct Target {
        Pool& pool;
        Animator& animator;
    };

    explicit AnimatorComponent3D(core::TypeRegistry& types);

    // Finds the animator of a component of this type, with the errors of `ComponentStore3D::locate`.
    [[nodiscard]] static Target find(const nodes3d::Component3D& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "animator";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

    // Runs the listeners of the events that the animators of every tree passed since the last delivery, in the order they passed them.
    void deliverEvents() const;

  private:
    static constexpr std::array<Phase, 1> kPhases{Phase::Update};

    std::shared_ptr<Queue> queue = std::make_shared<Queue>();
};

} // namespace haylen::animation3d
