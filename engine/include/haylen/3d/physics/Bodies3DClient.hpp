// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `aef7eb0b72a6d6b79548c4a0ed9d9f8df00236c7393c78e0142f0c95715cb918`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Bodies3D`, which calls the table of its provider. The bodies of the 3D worlds, such as the body that a component `body3d` of a node built, which plugins read, move and push. A body is known by its world and its handle, as the hits and the events of `Worlds3D` name it, and a body that was destroyed fails with `stale`. The type, the shape, the material and the filter of the body of a node are properties of its component, which `haylen.nodes.Trees` sets.
class Bodies3DClient final {
  public:
    // The body that the component of a node built.
    struct BodyOfNode {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BODIES3D_BODY_OF_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Bodies3D.BodyOfNode";

        HaylenHandle world{};
        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBodies3DBodyOfNode toC(const BodyOfNode& value) noexcept {
            HaylenPhysics3DBodies3DBodyOfNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static BodyOfNode fromC(const HaylenPhysics3DBodies3DBodyOfNode& value) noexcept {
            BodyOfNode result;
            result.world = value.world;
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // The node whose component built a body.
    struct NodeOfBody {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BODIES3D_NODE_OF_BODY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Bodies3D.NodeOfBody";

        std::uint64_t tree{};
        std::uint64_t node{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBodies3DNodeOfBody toC(const NodeOfBody& value) noexcept {
            HaylenPhysics3DBodies3DNodeOfBody result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            return result;
        }
        [[nodiscard]] static NodeOfBody fromC(const HaylenPhysics3DBodies3DNodeOfBody& value) noexcept {
            NodeOfBody result;
            result.tree = value.tree;
            result.node = value.node;
            result.next = value.header.next;
            return result;
        }
    };

    // The mass of a body.
    struct Mass {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BODIES3D_MASS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Bodies3D.Mass";

        float mass{};
        haylen::math::Vec3 center{};
        haylen::math::Vec3 inertia{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBodies3DMass toC(const Mass& value) noexcept {
            HaylenPhysics3DBodies3DMass result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mass = value.mass;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.inertia = haylen::core::ContractValues::toC(value.inertia);
            return result;
        }
        [[nodiscard]] static Mass fromC(const HaylenPhysics3DBodies3DMass& value) noexcept {
            Mass result;
            result.mass = value.mass;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.inertia = haylen::core::ContractValues::fromC(value.inertia);
            result.next = value.header.next;
            return result;
        }
    };

    // How a force or an impulse acts, whose zero value pushes the center of mass and wakes the body.
    struct PushOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Bodies3D.PushOptions";

        bool hasPoint{};
        haylen::math::Vec3 point{};
        bool keepsAsleep{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBodies3DPushOptions toC(const PushOptions& value) noexcept {
            HaylenPhysics3DBodies3DPushOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.keepsAsleep = value.keepsAsleep;
            return result;
        }
        [[nodiscard]] static PushOptions fromC(const HaylenPhysics3DBodies3DPushOptions& value) noexcept {
            PushOptions result;
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.keepsAsleep = value.keepsAsleep;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Bodies3D";

    Bodies3DClient() = default;
    explicit Bodies3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DBodies3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Bodies3DClient::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) const {
        HaylenPhysics3DBodies3DBodyOfNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfNode(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "findOfNode");
        return Bodies3DClient::BodyOfNode::fromC(result);
    }

    [[nodiscard]] Bodies3DClient::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics3DBodies3DNodeOfBody result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findNode(self, world, body, &result, failure.getError());
        failure.check(code, kName, "findNode");
        return Bodies3DClient::NodeOfBody::fromC(result);
    }

    [[nodiscard]] BodyTransform3D getTransform(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics3DBodyTransform3D result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTransform(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getTransform");
        return BodyTransform3D::fromC(result);
    }

    void setTransform(HaylenHandle world, HaylenHandle body, const BodyTransform3D& transform) const {
        const HaylenPhysics3DBodyTransform3D transformValue = BodyTransform3D::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, world, body, &transformValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    void moveTo(HaylenHandle world, HaylenHandle body, const BodyTransform3D& transform, float seconds) const {
        const HaylenPhysics3DBodyTransform3D transformValue = BodyTransform3D::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveTo(self, world, body, &transformValue, seconds, failure.getError());
        failure.check(code, kName, "moveTo");
    }

    [[nodiscard]] haylen::math::Vec3 getLinearVelocity(HaylenHandle world, HaylenHandle body) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLinearVelocity(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getLinearVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setLinearVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLinearVelocity(self, world, body, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setLinearVelocity");
    }

    [[nodiscard]] haylen::math::Vec3 getAngularVelocity(HaylenHandle world, HaylenHandle body) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAngularVelocity(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getAngularVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setAngularVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAngularVelocity(self, world, body, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setAngularVelocity");
    }

    [[nodiscard]] haylen::math::Vec3 getVelocityAt(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 point) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVelocityAt(self, world, body, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "getVelocityAt");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Bodies3DClient::Mass getMass(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics3DBodies3DMass result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMass(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getMass");
        return Bodies3DClient::Mass::fromC(result);
    }

    void applyForce(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 force, const Bodies3DClient::PushOptions& options) const {
        const HaylenPhysics3DBodies3DPushOptions optionsValue = Bodies3DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyForce(self, world, body, haylen::core::ContractValues::toC(force), &optionsValue, failure.getError());
        failure.check(code, kName, "applyForce");
    }

    void applyImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 impulse, const Bodies3DClient::PushOptions& options) const {
        const HaylenPhysics3DBodies3DPushOptions optionsValue = Bodies3DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyImpulse(self, world, body, haylen::core::ContractValues::toC(impulse), &optionsValue, failure.getError());
        failure.check(code, kName, "applyImpulse");
    }

    void applyTorque(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 torque, const Bodies3DClient::PushOptions& options) const {
        const HaylenPhysics3DBodies3DPushOptions optionsValue = Bodies3DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyTorque(self, world, body, haylen::core::ContractValues::toC(torque), &optionsValue, failure.getError());
        failure.check(code, kName, "applyTorque");
    }

    void applyAngularImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 impulse) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyAngularImpulse(self, world, body, haylen::core::ContractValues::toC(impulse), failure.getError());
        failure.check(code, kName, "applyAngularImpulse");
    }

    [[nodiscard]] bool isAwake(HaylenHandle world, HaylenHandle body) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isAwake(self, world, body, &result, failure.getError());
        failure.check(code, kName, "isAwake");
        return result;
    }

    void wake(HaylenHandle world, HaylenHandle body) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->wake(self, world, body, failure.getError());
        failure.check(code, kName, "wake");
    }

    void sleep(HaylenHandle world, HaylenHandle body) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sleep(self, world, body, failure.getError());
        failure.check(code, kName, "sleep");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle body) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Bodies3DClient::BodyOfNode fromInstance(HaylenInstance instance) const {
        HaylenPhysics3DBodies3DBodyOfNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Bodies3DClient::BodyOfNode::fromC(result);
    }

  private:
    const HaylenPhysics3DBodies3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
