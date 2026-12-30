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

#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/particles/EmitterConfig2D.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/ParticleSystem2D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "particles/OffscreenPause.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::particles2d {

// The `particles2d` component type of 2D nodes: the particles of an effect or of one emitter, born at the place of their node, turned and scaled with it, which advance after the scenes update while their node is on. The drawer leaves them out by where they flew and not by where their node is, and those that go on until the app stops them pause while no view shows them.
class ParticlesComponent2D final : public nodes::ComponentType {
  public:
    // The values of the particles: the package path of the `.particles2d` effect file that they play, empty for particles made in code, and whether endless ones pause while no view shows them.
    struct Settings {
        std::string effect{};
        bool pauseOffscreen = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One set of particles: its node, its settings, the path its effect loaded from, the effect that made them, so a clone makes its own, the system or the emitter that plays, whether it rested because its node was off, the sides of its node in the world and the speed at which it turned, in radians per second, when its particles last took a new room, the angle that it stood at in the last update, and the pause while no view shows it.
    struct Entry {
        nodes2d::Node2D node{};
        Settings settings{};
        std::string loaded{};
        std::shared_ptr<const ParticleEffect2D> effect{};
        std::shared_ptr<ParticleSystem2D> system{};
        std::shared_ptr<ParticleEmitter2D> emitter{};
        bool rested = false;
        std::array<math::Vec2, 2> sides{};
        float spin = 0.0F;
        float angle = 0.0F;
        particles::OffscreenPause<math::Rect2D> pause{};
    };

    class Pool final : public graphics2d::DrawablePool2D {
      public:
        Pool(const ParticlesComponent2D& particlesType, nodes2d::NodeTree2D& owner, assets::Manager& manager, core::JobSystem& workers, std::shared_ptr<GpuSimulation2D> simulation);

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

        // Places the particles of every node that is on at their node and advances them by the time of the phase. Particles whose node comes on again go on from where it stands now.
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;
        [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
        void draw(graphics2d::Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;

        void setEffect(std::size_t index, std::shared_ptr<const ParticleEffect2D> value);
        void setEmitter(std::size_t index, const EmitterConfig2D& value);

        // Places what the entry plays at its node as it stands now, so a burst that comes before the next run leaves from there, and returns the entry.
        const Entry& placeAtNode(std::size_t index);

      private:
        // What one entry plays, which a run keeps alive while it advances.
        struct Playing {
            std::shared_ptr<ParticleSystem2D> system{};
            std::shared_ptr<ParticleEmitter2D> emitter{};
        };

        // How the particles come to their node: along the way that it went, or after a rest without that way, where those that nobody saw resting come along.
        enum class Arrival : std::uint8_t {
            Moving,
            Rested,
            Unseen,
        };

        // Places what the entry plays by the world transform of its node.
        static void place(const Entry& entry, const math::Transform2D& world, Arrival arrival);

        // Whether the particles of the entry run in an update of the seconds, and the room that they take while they run unseen.
        [[nodiscard]] static bool advancePause(Entry& entry, float deltaSeconds) noexcept;
        static void measureRoom(Entry& entry);
        // Wakes the particles of a node whose sides in the world changed their room, or lets them rest on through an even turn.
        static void reshape(Entry& entry, const std::array<math::Vec2, 2>& sides, float deltaSeconds) noexcept;
        [[nodiscard]] static bool isTurn(const std::array<math::Vec2, 2>& from, const std::array<math::Vec2, 2>& to) noexcept;
        [[nodiscard]] static std::optional<math::Rect2D> getDrawnArea(const Entry& entry);

        // The room in world units of paused particles that showed nothing yet.
        static constexpr float kLeastRoom = 2.0F;

        // The share of the squared length of a side by which the rounding of a turn may change it.
        static constexpr float kTurnTolerance = 1e-4F;

        // The share by which the speed of a turn may change while particles rest, which the uneven lengths of frames stay under, and the least change in radians per second.
        static constexpr float kSpinTolerance = 0.1F;
        static constexpr float kLeastSpin = 1e-3F;

        nodes2d::NodeTree2D& tree;
        assets::Manager& assets;
        core::JobSystem& jobs;
        std::shared_ptr<GpuSimulation2D> gpu;
        std::vector<Entry> entries;
        std::vector<Playing> playing;

        // The seed of the next particles that the pool makes, so two torches side by side never flicker alike.
        std::uint64_t made = 0;
    };

    // Registers the values of particles in the types of the engine, loads effects through the assets of the engine, advances particles on its job system and gives the emitters that ask for the GPU its simulation.
    ParticlesComponent2D(core::TypeRegistry& types, assets::Manager& manager, core::JobSystem& workers, std::shared_ptr<GpuSimulation2D> simulation);

    // Plays the particles of an effect or of one emitter in a component of this type, which saving leaves out, and the entry of a component with what plays in it. Throws as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for no effect.
    static void setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect2D> value);
    static void setEmitter(const nodes::Component& component, const EmitterConfig2D& value);
    [[nodiscard]] static const Entry& getEntry(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "particles2d";
    }
    [[nodiscard]] std::string_view getGroup() const noexcept override {
        return graphics2d::DrawablePool2D::kGroup;
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    [[nodiscard]] static Pool& poolOf(const nodes::Component& component, std::size_t& index);

    assets::Manager& assets;
    core::JobSystem& jobs;
    std::shared_ptr<GpuSimulation2D> gpu;
};

} // namespace haylen::particles2d
