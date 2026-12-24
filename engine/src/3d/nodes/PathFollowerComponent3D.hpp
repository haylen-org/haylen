#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/nodes/PathComponent3D.hpp"
#include "3d/nodes/PathCurve3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/PathFollower3D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// The `pathFollower3d` component type of 3D nodes, which moves each node along a path at its speed, once per frame or with the fixed steps of the physics.
class PathFollowerComponent3D final : public nodes::ComponentType {
  public:
    // Everything that says where a follower is and goes, so a saved scene, a clone and a step of a snapshot go on from there: the path by the path of its node, or the nearest one above for an empty text, the distance along it, the speed, what happens at its ends and whether one that goes to and fro is on its way back.
    struct Settings {
        std::string path{};
        float distance = 0.0F;
        float speed = 0.0F;
        animation::Loop loop = animation::Loop::Loop;
        bool returning = false;
        PathFollower3D::Turning turning = PathFollower3D::Turning::Full;
        bool facesTravel = false;
        math::Vec3 offsetPosition{};
        bool fixedStep = false;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One follower, which lives in a shared pointer, so one that its own listener removes ends its event first.
    struct Follower {
        Node3D node{};
        Settings settings{};

        // The node of its path and the text that found it, and whether it already told that it finds none.
        Node3D path{};
        std::string found{};
        bool warned = false;

        // Whether it goes on moving after the last step that ran.
        bool moving = false;

        // Whether its component left its node, after which it tells nothing.
        bool removed = false;

        core::Signal<const PathFollower3D::Passage&> completed{};
        core::Signal<const PathFollower3D::Passage&> looped{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const PathFollowerComponent3D& followerType) noexcept : ComponentPool(followerType), pathFollowerType(followerType) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return followers.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &followers[index]->settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &followers[index]->settings;
        }

        // Throws `std::invalid_argument` for values that are not finite.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] const std::shared_ptr<Follower>& at(std::size_t index) const noexcept {
            return followers[index];
        }

      private:
        const PathFollowerComponent3D& pathFollowerType;
        std::vector<std::shared_ptr<Follower>> followers;
    };

    // Registers the values of a follower in the types of the engine. The followers find their paths by the type of the paths.
    PathFollowerComponent3D(core::TypeRegistry& types, std::shared_ptr<const PathComponent3D> pathType);

    // Finds a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static std::shared_ptr<Follower> find(const nodes::Component& component);

    // Finds the component of the path of a follower, or an invalid component.
    [[nodiscard]] nodes::Component findPath(Follower& follower) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "pathFollower3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<PathFollower3D::Event>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

    // Tells the listeners what the followers of every tree reached in the phase, once the pools ran, since a listener may change their components. A failure of a listener reaches the caller once every listener heard.
    void finishPhase(nodes::Phase phase, float seconds) const override;

  private:
    static constexpr std::array<nodes::Phase, 2> kPhases{nodes::Phase::FixedUpdate, nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // A direction flatter than this against the up of the path has no yaw, so the node keeps its own.
    static constexpr float kFlatLength = 1e-3F;

    struct Notice {
        std::shared_ptr<Follower> follower{};
        PathFollower3D::Passage passage{};
    };

    // Moves a follower for the seconds and places its node, or tells once that it finds no path.
    void move(const std::shared_ptr<Follower>& follower, float seconds) const;

    // Moves the distance of the settings along a path of the length.
    void travel(const std::shared_ptr<Follower>& follower, float length, float seconds) const;
    static void place(const Follower& follower, const PathCurve3D& curve);

    std::shared_ptr<const PathComponent3D> paths;

    // The notices of the pools of one phase, whose storage the next one reuses. The pools run on the frame thread alone.
    std::unique_ptr<std::vector<Notice>> notices;
};

} // namespace haylen::nodes3d
