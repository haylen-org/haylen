#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"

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
        core::Json longitudinalFriction{};
        core::Json lateralFriction{};
        bool driven = false;
        Track track = Track::None;

        friend bool operator==(const Wheel&, const Wheel&) = default;
    };

    // The properties of a wheel that are numbers, by their names.
    static constexpr std::array<std::pair<std::string_view, float Wheel::*>, 9> kNumbers{{{"radius", &Wheel::radius}, {"width", &Wheel::width}, {"suspensionMinLength", &Wheel::suspensionMinLength}, {"suspensionMaxLength", &Wheel::suspensionMaxLength}, {"suspensionFrequency", &Wheel::suspensionFrequency}, {"suspensionDamping", &Wheel::suspensionDamping}, {"maxSteerAngle", &Wheel::maxSteerAngle}, {"maxBrakeTorque", &Wheel::maxBrakeTorque}, {"maxHandBrakeTorque", &Wheel::maxHandBrakeTorque}}};

    // The properties of a wheel that hold its friction, by their names.
    static constexpr std::array<std::pair<std::string_view, core::Json Wheel::*>, 2> kFrictions{{{"longitudinalFriction", &Wheel::longitudinalFriction}, {"lateralFriction", &Wheel::lateralFriction}}};

    class Pool final : public nodes3d::ComponentPool3D {
      public:
        explicit Pool(std::shared_ptr<std::uint64_t> changes) noexcept : revision(std::move(changes)) {}

        void add(const nodes3d::Node3D& node, const core::Json& options) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Json get(std::size_t index, std::string_view property) const override;
        void set(std::size_t index, std::string_view property, const core::Json& value) override;
        [[nodiscard]] core::Json save(std::size_t index) const override;
        void run(Phase phase, const Batch& batch) override;

        [[nodiscard]] const Wheel& at(std::size_t index) const noexcept {
            return wheels[index];
        }

      private:
        static void write(Wheel& wheel, std::string_view property, const core::Json& value);
        [[nodiscard]] static core::Json read(const Wheel& wheel, std::string_view property);

        std::shared_ptr<std::uint64_t> revision;
        std::vector<Wheel> wheels;
    };

    VehicleWheelComponent3D();

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "vehicleWheel";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const Property> getProperties() const noexcept override {
        return properties;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

    // A count that grows whenever a wheel of any tree joins, leaves or changes, so a vehicle knows to gather its wheels again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return *revision;
    }

  private:
    std::array<Property, 13> properties;
    std::shared_ptr<std::uint64_t> revision = std::make_shared<std::uint64_t>(0);
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleWheelComponent3D::Track> {
    using Value = haylen::physics3d::VehicleWheelComponent3D::Track;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"none", Value::None}, {"left", Value::Left}, {"right", Value::Right}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
