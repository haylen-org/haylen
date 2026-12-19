#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::physics3d {

// The `vehicleWheel` component type of 3D nodes: a wheel of the vehicle of the parent of its node. Its node stays where the suspension of the wheel starts, in the space of the chassis, and the vehicle turns, steers and lowers the children of the node, the model of the wheel, as the wheel rides. The wheel itself runs in no phase, since its vehicle reads it.
class VehicleWheelComponent3D final : public nodes3d::ComponentType3D {
  public:
    // The track that a wheel of a tracked vehicle runs in, or none for a wheel of a car or a motorcycle.
    enum class Track : std::uint8_t {
        None,
        Left,
        Right,
    };

    // A wheel as its properties set it, with the meanings of `WheeledVehicle3D::Wheel` and `TrackedVehicle3D::Wheel`: whether the engine drives it and which track it runs in. Its frictions are the curves of a tire, the numbers of a wheel of a track, or null for the friction of a road tire or of a track, which the vehicle reads as it builds.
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
        core::Variant longitudinalFriction{};
        core::Variant lateralFriction{};
        bool driven = false;
        Track track = Track::None;

        friend bool operator==(const Wheel&, const Wheel&) = default;

        static void describe(core::TypeBuilder<Wheel>& type);
    };

    class Pool final : public nodes3d::ComponentPool3D {
      public:
        Pool(const VehicleWheelComponent3D& componentType, std::shared_ptr<std::uint64_t> changes) noexcept : ComponentPool3D(componentType), revision(std::move(changes)) {}

        void add(const nodes3d::Node3D& node, std::span<const Value> values) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const override;
        void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) override;
        void run(Phase phase, const Batch& batch) override;

        [[nodiscard]] const Wheel& at(std::size_t index) const noexcept {
            return wheels[index];
        }

      private:
        // Writes a value into a wheel. A friction takes a curve, one number or nil, which the vehicle reads further as it builds.
        void write(Wheel& wheel, const core::TypeDescriptor::Property& property, const core::Variant& value) const;

        std::shared_ptr<std::uint64_t> revision;
        std::vector<Wheel> wheels;
    };

    explicit VehicleWheelComponent3D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "vehicleWheel";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

    // A count that grows whenever a wheel of any tree joins, leaves or changes, so a vehicle knows to gather its wheels again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return *revision;
    }

  private:
    std::shared_ptr<std::uint64_t> revision = std::make_shared<std::uint64_t>(0);
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleWheelComponent3D::Track> : EnumTable<haylen::physics3d::VehicleWheelComponent3D::Track> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"left", Value::Left}, {"right", Value::Right}}};
};

} // namespace haylen::core
