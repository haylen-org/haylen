#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/LightComponent3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/TimeOfDay3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `timeOfDay3d` component type of 3D nodes: it turns the nodes of the `light3d` components of its tree that name themselves the sun and the moon to where a `lighting3d::TimeOfDay3D` puts them, and its own node with the stars, so an environment on that node turns its sky with them. It makes no light and changes only directions. In the late phase, before any light takes the place of its node, it moves the hour on by the length of its day.
class TimeOfDayComponent3D final : public nodes::ComponentType {
  public:
    // The moment, and how many seconds a whole day lasts, 0 for an hour that stands still.
    struct Settings {
        lighting3d::TimeOfDay3D::Options time{};
        float dayLength = 0.0F;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component, with the hour that its day reached, which holds what each frame adds to an hour of a day that lasts as long as a real one, and whether it already told that no light is its sun or its moon.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        double hour = 0.0;
        bool warned = false;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const TimeOfDayComponent3D& timeType) noexcept : ComponentPool(timeType), lights(*timeType.lights) {}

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

        // Throws `std::invalid_argument` with the errors of `lighting3d::TimeOfDay3D` and for a length of a day that is not finite or below 0.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

      private:
        // Moves the hour on by the seconds that passed. An hour past the end of the day goes on in the next one, and takes the day and the age of the moon along.
        static void advance(Entry& entry, float seconds);
        void place(Entry& entry) const;

        // Turns the nodes of the lights that show as the body to the rotation, and returns whether there is one.
        [[nodiscard]] bool turnLights(const nodes3d::Node3D& from, lighting3d::Light3D::SkyBody body, const math::Quat& rotation) const;

        // A node that already stands at the rotation does not change, so a time that stands still moves nothing.
        static void turn(nodes3d::Node3D node, const math::Quat& rotation);

        const LightComponent3D& lights;
        std::vector<Entry> entries;
    };

    // Registers the values of the type in the types of the engine. The type finds the lights of a tree through the type of lights.
    TimeOfDayComponent3D(core::TypeRegistry& types, std::shared_ptr<const LightComponent3D> lightType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "timeOfDay3d";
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
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::LateUpdate};

    std::shared_ptr<const LightComponent3D> lights;
};

} // namespace haylen::graphics3d
