#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/ShapeChild3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/StatePiece3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/3d/physics/WorldStats3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Ray3D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics3d {

// Converts the values of 3D physics between the C++ API and the plugin contract `haylen.physics3d`, whose enums list their values in the order of the C++ enums. The lists of a value of the contract borrow the storage that the caller hands in, so a conversion that reuses its storage allocates nothing once the storage fits. The shapes of a value cross as the objects of `haylen.physics3d.Shape3D`: a shape of a backend of a plugin as its own object, and a shape of a backend of the engine as the object that lends it.
class ContractTypes3D final {
  public:
    using ContactPoints = std::array<HaylenPhysics3DContactFilter3DContactPoint, ContactEvent3D::kMaxPoints>;

    // The lists of a shape, whose children cross as the objects of their shapes.
    struct ShapeLists {
        std::vector<HaylenVec3> points;
        std::vector<HaylenPhysics3DShapeChild3D> children;
    };

    // The lists of a template of soft bodies, with the faces and tetrahedra flat and the four weights of each skinned vertex.
    struct SoftBodyShapeLists {
        std::vector<HaylenVec3> vertices;
        std::vector<std::uint32_t> faces;
        std::vector<HaylenPhysics3DBackend3DEdge> edges;
        std::vector<std::uint32_t> tetrahedra;
        std::vector<HaylenMat4> inverseBinds;
        std::vector<std::array<HaylenPhysics3DBackend3DSkinWeight, 4>> weights;
        std::vector<HaylenPhysics3DBackend3DSkinnedVertex> skinned;
    };

    // The lists of the options of a joint: the six axes and the points of a path.
    struct JointLists {
        std::array<HaylenPhysics3DSimulation3DAxisSettings, 6> axes{};
        std::vector<HaylenVec3> pathPoints;
    };

    // The lists of a wheeled vehicle, with the curves of friction of every wheel one after another.
    struct WheeledLists {
        std::vector<HaylenVec2> friction;
        std::vector<HaylenPhysics3DWheeledVehicleMotion3DWheel> wheels;
        std::vector<HaylenPhysics3DWheeledVehicleMotion3DDifferential> differentials;
        std::vector<HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar> antiRollBars;
    };

    // The lists of a tracked vehicle.
    struct TrackedLists {
        std::vector<HaylenPhysics3DTrackedVehicleMotion3DWheel> wheels;
        std::vector<std::uint32_t> leftWheels;
        std::vector<std::uint32_t> rightWheels;
    };

    template <typename To, typename From> [[nodiscard]] static constexpr To toEnum(From value) noexcept {
        return static_cast<To>(static_cast<std::underlying_type_t<From>>(value));
    }

    // Returns a sink that converts each item of the contract and appends it to the list.
    template <typename Item, typename Value> [[nodiscard]] static HaylenSink appendTo(std::vector<Value>& list) noexcept {
        return {.write = &ContractTypes3D::append<Item, Value>, .user = &list};
    }

    // Returns a sink that appends the pieces of a saved state to the bytes.
    [[nodiscard]] static HaylenSink appendBytesTo(std::vector<std::byte>& bytes) noexcept;

    // Writes the bytes into a sink of the contract as one piece of a saved state.
    static void writeBytes(HaylenSink sink, std::span<const std::byte> bytes);

    // Writes one item into a sink of the contract.
    template <typename Item> static void write(HaylenSink sink, const Item& item) {
        const auto converted = Item::toC(item);
        sink.write(sink.user, &converted);
    }

    [[nodiscard]] static Simulation3DClient::Settings toContract(const WorldSettings3D& value) noexcept;
    [[nodiscard]] static WorldSettings3D fromContract(const Simulation3DClient::Settings& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Stats toContract(const WorldStats3D& value) noexcept;
    [[nodiscard]] static WorldStats3D fromContract(const Simulation3DClient::Stats& value) noexcept;
    [[nodiscard]] static Simulation3DClient::StepReport toContract(const Simulation3D::StepReport& value) noexcept;
    [[nodiscard]] static Simulation3D::StepReport fromContract(const Simulation3DClient::StepReport& value) noexcept;
    [[nodiscard]] static BodyTransform3D toContract(const Body3D::Transform& value) noexcept;
    [[nodiscard]] static Body3D::Transform fromContract(const BodyTransform3D& value) noexcept;
    [[nodiscard]] static Simulation3DClient::MotionLocks toContract(const Body3D::MotionLocks& value) noexcept;
    [[nodiscard]] static Body3D::MotionLocks fromContract(const Simulation3DClient::MotionLocks& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Events toContract(const Body3D::Events& value) noexcept;
    [[nodiscard]] static Body3D::Events fromContract(const Simulation3DClient::Events& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Filter toContract(const CollisionFilter3D& value) noexcept;
    [[nodiscard]] static CollisionFilter3D fromContract(const Simulation3DClient::Filter& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Spring toContract(const Joint3D::Spring& value) noexcept;
    [[nodiscard]] static Joint3D::Spring fromContract(const Simulation3DClient::Spring& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Motor toContract(const Joint3D::Motor& value) noexcept;
    [[nodiscard]] static Joint3D::Motor fromContract(const Simulation3DClient::Motor& value) noexcept;
    [[nodiscard]] static Simulation3DClient::AxisSettings toContract(const Joint3D::AxisSettings& value) noexcept;
    [[nodiscard]] static Joint3D::AxisSettings fromContract(const Simulation3DClient::AxisSettings& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Load toContract(const Joint3D::Load& value) noexcept;
    [[nodiscard]] static Joint3D::Load fromContract(const Simulation3DClient::Load& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Forces toContract(const Simulation3D::Forces& value) noexcept;
    [[nodiscard]] static Simulation3D::Forces fromContract(const Simulation3DClient::Forces& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Hit toContract(const Simulation3D::Hit& value) noexcept;
    [[nodiscard]] static Simulation3D::Hit fromContract(const Simulation3DClient::Hit& value) noexcept;
    [[nodiscard]] static Simulation3D::BodyId fromContract(const Simulation3DClient::BodyEntry& value) noexcept;
    [[nodiscard]] static Simulation3D::JointId fromContract(const Simulation3DClient::JointEntry& value) noexcept;
    [[nodiscard]] static Simulation3D::SoftBodyId fromContract(const Simulation3DClient::SoftBodyEntry& value) noexcept;
    [[nodiscard]] static Simulation3DClient::Ray toContract(const math::Ray3D& value) noexcept;
    [[nodiscard]] static math::Ray3D fromContract(const Simulation3DClient::Ray& value) noexcept;
    [[nodiscard]] static Simulation3DClient::JointRow toContract(const Simulation3D::JointRow& value) noexcept;
    [[nodiscard]] static Simulation3D::JointRow fromContract(const Simulation3DClient::JointRow& value) noexcept;
    [[nodiscard]] static ContactFilter3DClient::ContactMaterial toContract(const ContactListener3D::Settings& value) noexcept;
    [[nodiscard]] static ContactListener3D::Settings fromContract(const ContactFilter3DClient::ContactMaterial& value) noexcept;
    [[nodiscard]] static CharacterMotion3DClient::Ground toContract(const CharacterGround3D::Found& value) noexcept;
    [[nodiscard]] static CharacterGround3D::Found fromContract(const CharacterMotion3DClient::Ground& value) noexcept;
    [[nodiscard]] static WheeledVehicleMotion3DClient::WheelState toContract(const VehicleWheelState3D& value) noexcept;
    [[nodiscard]] static VehicleWheelState3D fromContract(const WheeledVehicleMotion3DClient::WheelState& value) noexcept;
    [[nodiscard]] static WheeledVehicleMotion3DClient::Input toContract(const WheeledVehicle3D::Input& value) noexcept;
    [[nodiscard]] static WheeledVehicle3D::Input fromContract(const WheeledVehicleMotion3DClient::Input& value) noexcept;
    [[nodiscard]] static TrackedVehicleMotion3DClient::Input toContract(const TrackedVehicle3D::Input& value) noexcept;
    [[nodiscard]] static TrackedVehicle3D::Input fromContract(const TrackedVehicleMotion3DClient::Input& value) noexcept;
    [[nodiscard]] static math::Vec3 fromContract(const Shape3DClient::Corner& value) noexcept;

    // The ids that a query ignores cross as they are, since an id of a body is as wide as its handle.
    [[nodiscard]] static Simulation3DClient::QueryFilter toContract(const Simulation3D::QueryFilter& value) noexcept;
    [[nodiscard]] static Simulation3D::QueryFilter fromContract(const Simulation3DClient::QueryFilter& value) noexcept;

    // The points of the contact borrow the storage.
    [[nodiscard]] static ContactFilter3DClient::Contact toContract(const Simulation3D::Event& value, ContactPoints& points) noexcept;
    // Throws `std::invalid_argument` for a contact of more points than a contact holds.
    [[nodiscard]] static Simulation3D::Event fromContract(const ContactFilter3DClient::Contact& value);

    // The shapes of the options cross as the objects of their shapes, and the chain of the options crosses with them.
    [[nodiscard]] static Simulation3DClient::BodyOptions toContract(const Body3D::Options& value);
    [[nodiscard]] static Body3D::Options fromContract(const Simulation3DClient::BodyOptions& value);
    [[nodiscard]] static CharacterMotion3DClient::Options toContract(const Character3D::Options& value);
    [[nodiscard]] static Character3D::Options fromContract(const CharacterMotion3DClient::Options& value);
    [[nodiscard]] static RigidCharacterMotion3DClient::Options toContract(const RigidCharacter3D::Options& value);
    [[nodiscard]] static RigidCharacter3D::Options fromContract(const RigidCharacterMotion3DClient::Options& value);
    [[nodiscard]] static Simulation3DClient::SoftBodyOptions toContract(const SoftBody3D::Options& value);
    [[nodiscard]] static SoftBody3D::Options fromContract(const Simulation3DClient::SoftBodyOptions& value);
    [[nodiscard]] static WheeledVehicleMotion3DClient::Options toContract(const WheeledVehicle3D::Options& value, WheeledLists& lists);
    [[nodiscard]] static WheeledVehicle3D::Options fromContract(const WheeledVehicleMotion3DClient::Options& value);
    [[nodiscard]] static TrackedVehicleMotion3DClient::Options toContract(const TrackedVehicle3D::Options& value, TrackedLists& lists);
    [[nodiscard]] static TrackedVehicle3D::Options fromContract(const TrackedVehicleMotion3DClient::Options& value);

    // The options of the vehicles that plugins add, without their shapes, whose handles belong to the provider of the shapes.
    [[nodiscard]] static Vehicles3DClient::WheeledOptions toShapeless(const WheeledVehicle3D::Options& value, WheeledLists& lists);
    [[nodiscard]] static WheeledVehicle3D::Options fromShapeless(const Vehicles3DClient::WheeledOptions& value);
    [[nodiscard]] static Vehicles3DClient::TrackedOptions toShapeless(const TrackedVehicle3D::Options& value, TrackedLists& lists);
    [[nodiscard]] static TrackedVehicle3D::Options fromShapeless(const Vehicles3DClient::TrackedOptions& value);
    [[nodiscard]] static Backend3DClient::ShapeSettings toContract(const CollisionShape3D::Settings& value, ShapeLists& lists);
    [[nodiscard]] static CollisionShape3D::Settings fromContract(const Backend3DClient::ShapeSettings& value);
    [[nodiscard]] static Backend3DClient::SoftBodyShapeSettings toContract(const SoftBodyShape3D::Settings& value, SoftBodyShapeLists& lists);
    // Throws `std::invalid_argument` for faces or tetrahedra whose lists do not split into whole ones.
    [[nodiscard]] static SoftBodyShape3D::Settings fromContract(const Backend3DClient::SoftBodyShapeSettings& value);

    // The joints that a gear or a rack couples cross as their ids, which a joint of the other side names with a handle of no world.
    [[nodiscard]] static Simulation3DClient::JointOptions toContract(Joint3D::Type type, Simulation3D::BodyId first, std::optional<Simulation3D::BodyId> second, const Joint3D::Options& value, JointLists& lists);
    [[nodiscard]] static Joint3D::Options fromContract(const Simulation3DClient::JointOptions& value);

  private:
    template <typename Item, typename Value> static void append(void* user, const void* item) noexcept {
        using CForm = decltype(Item::toC(std::declval<const Item&>()));
        // clang-format off
        platform::BoundaryGuard::run(__func__, [user, item] {
            const Item value = Item::fromC(*static_cast<const CForm*>(item));
            static_cast<std::vector<Value>*>(user)->push_back(ContractTypes3D::fromContract(value));
        });
        // clang-format on
    }

    // Convert everything of the options of a vehicle besides its shape, which a backend takes as an object and a plugin gives as a handle.
    template <typename Crossing> [[nodiscard]] static Crossing toVehicle(const WheeledVehicle3D::Options& value, WheeledLists& lists);
    template <typename Crossing> [[nodiscard]] static Crossing toVehicle(const TrackedVehicle3D::Options& value, TrackedLists& lists);
    template <typename Crossing> [[nodiscard]] static WheeledVehicle3D::Options fromWheeled(const Crossing& value);
    template <typename Crossing> [[nodiscard]] static TrackedVehicle3D::Options fromTracked(const Crossing& value);

    static void appendBytes(void* user, const void* item) noexcept;
    [[nodiscard]] static WheeledVehicleMotion3DClient::VehicleEngine toContract(const VehicleEngine3D& value) noexcept;
    [[nodiscard]] static VehicleEngine3D fromContract(const WheeledVehicleMotion3DClient::VehicleEngine& value) noexcept;
    [[nodiscard]] static WheeledVehicleMotion3DClient::Gearbox toContract(const VehicleGearbox3D& value) noexcept;
    [[nodiscard]] static VehicleGearbox3D fromContract(const WheeledVehicleMotion3DClient::Gearbox& value);
    [[nodiscard]] static std::vector<math::Vec3> fromContract(std::span<const HaylenVec3> points);
    static void appendPoints(std::span<const math::Vec3> points, std::vector<HaylenVec3>& target);
    [[nodiscard]] static std::optional<std::size_t> toWheel(std::int32_t value) noexcept;
    [[nodiscard]] static std::int32_t fromWheel(std::optional<std::size_t> value) noexcept;
};

} // namespace haylen::physics3d
