#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PortableStateError3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The portable state of a 3D world in the format of Haylen, which `PhysicsWorld3D::encode` writes and `PhysicsWorld3D::decode` reads. It starts with a signature and the version of the format and lists the gravity, the origin that the places of the bodies stand around, the bodies that the app added and the joints between them, each value little-endian in records whose layout the type of each joint decides, so no update of the physics library changes it. The reader treats every byte as hostile.
class PortableState3D final {
  public:
    static void save(const PhysicsWorld3D& world, std::vector<std::byte>& bytes);

    // Reads and checks the whole state and the bodies and joints of the world before it writes anything. Throws `PortableStateError3D`.
    static void restore(PhysicsWorld3D& world, std::span<const std::byte> bytes);

  private:
    struct BodyEntry {
        Body3D::Type type = Body3D::Type::Dynamic;
        Body3D::MotionQuality motionQuality = Body3D::MotionQuality::Discrete;
        Body3D::MotionLocks locks{};
        CollisionShape3D::Kind shape = CollisionShape3D::Kind::Sphere;
        Body3D::CombineRule frictionCombine = Body3D::CombineRule::Average;
        Body3D::CombineRule restitutionCombine = Body3D::CombineRule::Average;
        bool sleepEnabled = true;
        bool awake = true;
        bool sensor = false;
        bool collideWithStatic = false;
        bool enhancedInternalEdgeRemoval = false;
        bool enabled = true;
        Body3D::Events events{};
        CollisionFilter3D filter{};
        Body3D::Transform transform{};
        math::Vec3 linearVelocity{};
        math::Vec3 angularVelocity{};
        float mass = 0.0F;
        math::Vec3 inertia{};
        math::Vec3 centerOfMass{};
        float linearDamping = 0.0F;
        float angularDamping = 0.0F;
        float gravityScale = 0.0F;
        float maxLinearSpeed = 0.0F;
        float maxAngularSpeed = 0.0F;
        float friction = 0.0F;
        float restitution = 0.0F;
    };

    // A joint with the places of its bodies in the list of bodies of the state, and the settings that its type has.
    struct JointEntry {
        Joint3D::Type type = Joint3D::Type::Fixed;
        std::uint32_t first = 0;
        std::optional<std::uint32_t> second;
        bool enabled = true;
        int priority = 0;
        std::optional<float> breakForce;
        std::optional<float> breakTorque;
        float lower = 0.0F;
        float upper = 0.0F;
        Joint3D::Spring limitSpring{};
        float friction = 0.0F;
        float halfConeAngle = 0.0F;
        float planeHalfConeAngle = 0.0F;
        Joint3D::Motor motor{};
        Joint3D::Motor swingMotor{};
        math::Quat targetRotation = math::Quat::identity();
        math::Vec3 targetAngularVelocity{};
        std::array<Joint3D::AxisSettings, 6> axes{};
    };

    struct Contents {
        math::Vec3 gravity{};
        math::DVec3 origin{};
        std::vector<BodyEntry> bodies;
        std::vector<JointEntry> joints;
    };

    // A joint of the world with the places of its bodies among the bodies of the state.
    struct JointPlace {
        Simulation3D::JointId id = 0;
        std::uint32_t first = 0;
        std::optional<std::uint32_t> second;
    };

    // The bodies that the app added and the joints between them, in the order of their slots, which the state lists.
    struct Parts {
        std::vector<Simulation3D::BodyId> bodies;
        std::vector<JointPlace> joints;
    };

    // Writes values little-endian after the bytes that the list holds.
    class Writer final {
      public:
        explicit Writer(std::vector<std::byte>& target) noexcept : bytes(target) {}

        void writeByte(std::uint8_t value);
        void writeUnsigned(std::uint32_t value);
        void writeFloat(float value);
        void writeVector(math::Vec3 value);
        void writePlace(math::DVec3 value);
        void writeRotation(const math::Quat& value);
        void writeSpring(const Joint3D::Spring& value);
        void writeMotor(const Joint3D::Motor& value);

      private:
        std::vector<std::byte>& bytes;
    };

    // Reads values little-endian in order, and throws `PortableStateError3D` for a value past the last byte, a float that is not a number and an enum or a switch that the format does not know.
    class Reader final {
      public:
        explicit Reader(std::span<const std::byte> source) noexcept : bytes(source) {}

        [[nodiscard]] std::uint8_t readByte();
        [[nodiscard]] std::uint32_t readUnsigned();
        [[nodiscard]] float readFloat();
        [[nodiscard]] math::Vec3 readVector();
        [[nodiscard]] math::DVec3 readPlace();
        [[nodiscard]] math::Quat readRotation();
        [[nodiscard]] Joint3D::Spring readSpring();
        [[nodiscard]] Joint3D::Motor readMotor();

        // Reads a byte that names a value of an enum of `count` values, or holds no switch beyond the bits of `mask`.
        [[nodiscard]] std::uint8_t readEnum(std::uint8_t count);
        [[nodiscard]] std::uint8_t readSwitches(std::uint8_t mask);

        [[nodiscard]] std::size_t getRemaining() const noexcept {
            return bytes.size() - offset;
        }

      private:
        std::span<const std::byte> bytes;
        std::size_t offset = 0;
    };

    static constexpr std::array<std::byte, 4> kSignature{std::byte{'H'}, std::byte{'P'}, std::byte{'W'}, std::byte{'3'}};
    static constexpr std::uint32_t kVersion = 2;

    // The bytes of a body, and the fewest bytes of a joint, a fixed joint without a second body.
    static constexpr std::size_t kBodyBytes = 128;
    static constexpr std::size_t kJointBytes = 22;

    // The switches of a body and of a joint in their bytes.
    static constexpr std::uint8_t kSleepEnabled = 1U << 0U;
    static constexpr std::uint8_t kAwake = 1U << 1U;
    static constexpr std::uint8_t kSensor = 1U << 2U;
    static constexpr std::uint8_t kCollideWithStatic = 1U << 3U;
    static constexpr std::uint8_t kEdgeRemoval = 1U << 4U;
    static constexpr std::uint8_t kEnabled = 1U << 5U;
    static constexpr std::uint8_t kBodySwitches = 0x3FU;
    static constexpr std::uint8_t kLockSwitches = 0x3FU;
    static constexpr std::uint8_t kEventSwitches = 0x1FU;
    static constexpr std::uint8_t kJointEnabled = 1U << 0U;
    static constexpr std::uint8_t kJointSecond = 1U << 1U;
    static constexpr std::uint8_t kJointBreakForce = 1U << 2U;
    static constexpr std::uint8_t kJointBreakTorque = 1U << 3U;
    static constexpr std::uint8_t kJointSwitches = 0x0FU;

    [[nodiscard]] static Parts collect(const Simulation3D& simulation);

    // Moves the places of the bodies of the state to another origin.
    static void moveTo(math::DVec3 origin, Contents& contents);
    [[nodiscard]] static Contents capture(const PhysicsWorld3D& world, const Parts& parts);
    [[nodiscard]] static BodyEntry captureBody(const Simulation3D& simulation, Simulation3D::BodyId id);
    [[nodiscard]] static JointEntry captureJoint(const PhysicsWorld3D& world, const Simulation3D& simulation, const JointPlace& place);

    static void write(const Contents& contents, std::vector<std::byte>& bytes);
    static void writeBody(Writer& writer, const BodyEntry& body);
    static void writeJoint(Writer& writer, const JointEntry& joint);

    [[nodiscard]] static Contents read(std::span<const std::byte> bytes);
    [[nodiscard]] static BodyEntry readBody(Reader& reader);
    [[nodiscard]] static JointEntry readJoint(Reader& reader, std::size_t bodyCount);

    // Throws `PortableStateError3D` with `PhysicsWorld3D` for bodies and joints that differ from those of the world, and with `Value` for a value that a body or a joint does not take.
    static void check(const PhysicsWorld3D& world, const Parts& parts, const Contents& contents);
    static void checkBody(const PhysicsWorld3D& world, Simulation3D::BodyId id, const BodyEntry& body);
    static void checkJoint(const JointEntry& joint);

    static void apply(PhysicsWorld3D& world, const Parts& parts, const Contents& contents);
    static void applyBody(PhysicsWorld3D& world, Simulation3D::BodyId id, const BodyEntry& body);
    static void applyJoint(PhysicsWorld3D& world, Simulation3D::JointId id, const JointEntry& joint);

    // The settings that each type of joint has, which its record holds.
    [[nodiscard]] static bool hasLimits(Joint3D::Type type) noexcept;
    [[nodiscard]] static bool hasLimitSpring(Joint3D::Type type) noexcept;
    [[nodiscard]] static bool hasFriction(Joint3D::Type type) noexcept;
    [[nodiscard]] static bool hasCone(Joint3D::Type type) noexcept;
    [[nodiscard]] static bool hasMotor(Joint3D::Type type) noexcept;
};

} // namespace haylen::physics3d
