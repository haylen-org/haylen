#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "particles/OffscreenPause.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics3d {
class Graphics3DPlugin;
}

namespace haylen::physics3d {
class Physics3DPlugin;
class PhysicsWorld3D;
} // namespace haylen::physics3d

namespace haylen::particles3d {

class HeightField3D;
class ParticleKit3D;

// The `particles3d` component type of 3D nodes: the particles of an effect or of one emitter in the render world of the world of its tree, born at the place of their node, turned and scaled with it, which advance after the scenes update while their node is on. Those that go on until the app stops them pause while no view shows them. Particles that collide with the world hit the bodies of the physics world of the tree.
class ParticlesComponent3D final : public nodes::ComponentType {
  public:
    // The values of the particles: the package path of the `.particles3d` effect file that they play, empty for particles made in code, and whether endless ones pause while no view shows them.
    struct Settings {
        std::string effect{};
        bool pauseOffscreen = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What a script made the particles of one emitter collide with besides the physics world of the tree, which they follow by themselves, and what pushes them.
    struct Surfaces {
        std::uint32_t mask = ~std::uint32_t{0};
        std::shared_ptr<const HeightField3D> heights{};
        PlacedDistanceField3D field{};
        PlacedVectorField3D vectors{};
    };

    // One set of particles: its node, its settings, the path its effect loaded from, the effect that made them, so a clone makes its own, the system or the emitter that plays, the surfaces of each emitter that played last, which the next ones take, whether it rested because its node was off, the pause while no view shows it, the rotation and the scale of its node since the pause learned its room, and the box in the world that holds what it shows.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::string loaded{};
        std::shared_ptr<const ParticleEffect3D> effect{};
        std::shared_ptr<ParticleSystem3D> system{};
        std::shared_ptr<ParticleEmitter3D> emitter{};
        std::vector<Surfaces> surfaces{};
        bool rested = false;
        particles::OffscreenPause<math::Box3D> pause{};
        math::Quat rotation = math::Quat::identity();
        float scale = 1.0F;
        std::optional<math::Box3D> shown{};
    };

    // What the pools of the type work with, which lives as long as the plugin runs.
    struct Services {
        assets::Manager& assets;
        core::JobSystem& jobs;
        const graphics3d::Graphics3DPlugin& graphics;
        const physics3d::Physics3DPlugin& physics;
        std::shared_ptr<ParticleKit3D> kit;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ParticlesComponent3D& particlesType, nodes3d::NodeTree3D& owner);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Loads the effect that the settings name, which throws as the assets of the engine do for an effect that does not load.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Follows the worlds of the tree, places the particles of every node that is on at their node and advances them by the time of the phase. The particles of a node that is off leave the render world, and go on from where it stands once it comes on again.
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        void setEffect(std::size_t index, std::shared_ptr<const ParticleEffect3D> value);
        void setEmitter(std::size_t index, const EmitterConfig3D& value);

        // Places what the entry plays at its node as it stands now, so a burst that comes before the next run leaves from there, and returns the entry.
        const Entry& placeAtNode(std::size_t index);

      private:
        // The part of the render world that hears which views show the particles of the pool, which keeps no instance there.
        class Sight final : public graphics3d::RenderWorld3D::Part {
          public:
            explicit Sight(Pool& owner) noexcept : pool(owner) {}

            void prepare(graphics3d::RenderWorld3D& world) override;
            void see(const graphics3d::RenderWorld3D::View& view) override;
            void leave(graphics3d::RenderWorld3D& world) noexcept override;

          private:
            Pool& pool;
        };

        // How the particles come to their node: along the way that it went, or after a rest without that way, where those that nobody saw resting come along.
        enum class Arrival : std::uint8_t {
            Moving,
            Rested,
            Unseen,
        };

        // The least share by which the scale of a node changes the room of its particles, and the cosine of half the turn that does, which the rounding of a node that only moves never reaches.
        static constexpr float kScaleTolerance = 1.0e-4F;
        static constexpr float kSameTurn = 1.0F - 1.0e-6F;

        // The room in meters of paused particles that showed nothing yet.
        static constexpr float kLeastRoom = 0.1F;

        // What one entry plays, which a run keeps alive while it advances.
        struct Playing {
            std::shared_ptr<ParticleSystem3D> system{};
            std::shared_ptr<ParticleEmitter3D> emitter{};
        };

        // Gives the entry what it plays from now on, in place of what it played.
        void play(Entry& entry, std::shared_ptr<ParticleSystem3D> system, std::shared_ptr<ParticleEmitter3D> emitter);
        [[nodiscard]] static std::shared_ptr<graphics3d::RenderWorld3D::Part> getPart(const Entry& entry);
        template <typename Visit> static void forEachEmitter(const Entry& entry, Visit&& visit);

        // Keeps the surfaces of what plays, and leaves the ones that the entry holds while nothing plays.
        static void keepSurfaces(Entry& entry);
        void release(const Entry& entry) noexcept;
        void releaseAll() noexcept;

        // Follows the render world and the physics world of the tree.
        void follow();
        template <typename Particles> static void place(Particles& particles, const nodes3d::Node3D& node, Arrival arrival);
        static void place(const Entry& entry, Arrival arrival);

        // Particles have one scale, so a node with a scale of its own on each axis gives them the one that keeps its volume.
        [[nodiscard]] static float getScale(const nodes3d::Node3D& node);

        // Wakes the particles of a node that turned or scaled, unless they look the same turned.
        static void reshape(Entry& entry);

        // Lets the particles that the view shows run, and brings those that rested to their node before the view draws them.
        void see(const graphics3d::RenderWorld3D::View& view);

        // The box in the world where the particles of the entry would show, or nothing for particles that show nothing.
        [[nodiscard]] static std::optional<math::Box3D> getBox(const Entry& entry);

        // Measures what the particles show after an update.
        static void measure(Entry& entry);

        Services services;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::vector<Playing> playing;

        // The seed of the next particles that the pool makes, so two torches side by side never flicker alike.
        std::uint64_t made = 0;
        std::shared_ptr<graphics3d::RenderWorld3D> attached;
        std::shared_ptr<Sight> sight;
        std::shared_ptr<physics3d::PhysicsWorld3D> bodies;

        // The render world moves the particles that it holds as the origin of the tree moves, and the pool moves those of the nodes that are off.
        core::Connection shifted;
    };

    // Registers the values of particles in the types of the engine.
    ParticlesComponent3D(core::TypeRegistry& types, Services shared);

    // Plays the particles of an effect or of one emitter in a component of this type, which saving leaves out, and the entry of a component with what plays in it. Throws as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for no effect.
    static void setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect3D> value);
    static void setEmitter(const nodes::Component& component, const EmitterConfig3D& value);
    [[nodiscard]] static const Entry& getEntry(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "particles3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    [[nodiscard]] static Pool& poolOf(const nodes::Component& component, std::size_t& index);

    Services services;
};

} // namespace haylen::particles3d
