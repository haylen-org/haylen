#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::physics3d {

// The `vehicleWheel3d` component type of 3D nodes: a wheel of the vehicle of the parent of its node. Its node stays where the suspension of the wheel starts, in the space of the chassis, and the vehicle turns, steers and lowers the children of the node, the model of the wheel, as the wheel rides. The wheel itself runs in no phase, since its vehicle reads it.
class VehicleWheelComponent3D final : public nodes::ComponentType {
  public:
    // The track that a wheel of a tracked vehicle runs in, or none for a wheel of a car or a motorcycle.
    enum class Track : std::uint8_t {
        None,
        Left,
        Right,
    };

    // A wheel, which is the values of its component, with the meanings of `WheeledVehicle3D::Wheel` and `TrackedVehicle3D::Wheel`: whether the engine drives it and which track it runs in. The friction curves serve a tire and the friction numbers a wheel of a track, so each kind reads its own.
    struct Wheel {
        float radius = 0.3F;
        float width = 0.1F;
        float suspensionMinLength = 0.3F;
        float suspensionMaxLength = 0.5F;
        float suspensionFrequency = 1.5F;
        float suspensionDamping = 0.5F;
        float maxSteerAngle = 0.0F;
        float maxBrakeTorque = 1500.0F;
        float maxHandBrakeTorque = 4000.0F;
        std::vector<math::Vec2> longitudinalFriction = WheeledVehicle3D::Wheel{}.longitudinalFriction;
        std::vector<math::Vec2> lateralFriction = WheeledVehicle3D::Wheel{}.lateralFriction;
        float trackLongitudinalFriction = TrackedVehicle3D::Wheel{}.longitudinalFriction;
        float trackLateralFriction = TrackedVehicle3D::Wheel{}.lateralFriction;
        bool driven = false;
        Track track = Track::None;

        static void describe(core::TypeBuilder<Wheel>& type);

        friend bool operator==(const Wheel&, const Wheel&) = default;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const VehicleWheelComponent3D& wheelType, std::shared_ptr<std::uint64_t> changes) noexcept : ComponentPool(wheelType), revision(std::move(changes)) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return wheels.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &wheels[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &wheels[index];
        }

        // Checks the numbers of the wheel and tells the vehicles to gather their wheels again. Throws `std::invalid_argument` for a number that is not finite and a friction curve whose points are not finite.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] const Wheel& at(std::size_t index) const noexcept {
            return wheels[index];
        }

      private:
        std::shared_ptr<std::uint64_t> revision;
        std::vector<Wheel> wheels;
    };

    // Registers the values of a wheel in the types of the engine.
    explicit VehicleWheelComponent3D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "vehicleWheel3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

    // A count that grows whenever a wheel of any tree joins, leaves or changes, so a vehicle knows to gather its wheels again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return *revision;
    }

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<std::uint64_t> revision = std::make_shared<std::uint64_t>(0);
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleWheelComponent3D::Track> : EnumTable<haylen::physics3d::VehicleWheelComponent3D::Track> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"left", Value::Left}, {"right", Value::Right}}};
};

} // namespace haylen::core
