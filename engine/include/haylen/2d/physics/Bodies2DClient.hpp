// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `bc62497385c2d84015493a734374e4780ba1940e00e15f16f998a7950471b04e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Bodies2D`, which calls the table of its provider. The bodies of the 2D worlds, such as the body that a component `body2d` of a node built, which plugins read, move and push. A body is known by its world and its handle, as the hits and the events of `Worlds2D` name it, and a body that was destroyed fails with `stale`. The type, the shape, the material and the filter of the body of a node are properties of its component, which `haylen.nodes.Trees` sets.
class Bodies2DClient final {
  public:
    // The body that the component of a node built.
    struct BodyOfNode {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_BODIES2D_BODY_OF_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Bodies2D.BodyOfNode";

        HaylenHandle world{};
        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DBodies2DBodyOfNode toC(const BodyOfNode& value) noexcept {
            HaylenPhysics2DBodies2DBodyOfNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static BodyOfNode fromC(const HaylenPhysics2DBodies2DBodyOfNode& value) noexcept {
            BodyOfNode result;
            result.world = value.world;
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // The node whose component built a body.
    struct NodeOfBody {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_BODIES2D_NODE_OF_BODY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Bodies2D.NodeOfBody";

        std::uint64_t tree{};
        std::uint64_t node{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DBodies2DNodeOfBody toC(const NodeOfBody& value) noexcept {
            HaylenPhysics2DBodies2DNodeOfBody result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            return result;
        }
        [[nodiscard]] static NodeOfBody fromC(const HaylenPhysics2DBodies2DNodeOfBody& value) noexcept {
            NodeOfBody result;
            result.tree = value.tree;
            result.node = value.node;
            result.next = value.header.next;
            return result;
        }
    };

    // The mass of a body.
    struct Mass {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_BODIES2D_MASS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Bodies2D.Mass";

        float mass{};
        haylen::math::Vec2 center{};
        float inertia{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DBodies2DMass toC(const Mass& value) noexcept {
            HaylenPhysics2DBodies2DMass result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mass = value.mass;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.inertia = value.inertia;
            return result;
        }
        [[nodiscard]] static Mass fromC(const HaylenPhysics2DBodies2DMass& value) noexcept {
            Mass result;
            result.mass = value.mass;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.inertia = value.inertia;
            result.next = value.header.next;
            return result;
        }
    };

    // How a force or an impulse acts, whose zero value pushes the center of mass and wakes the body.
    struct PushOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Bodies2D.PushOptions";

        bool hasPoint{};
        haylen::math::Vec2 point{};
        bool keepsAsleep{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DBodies2DPushOptions toC(const PushOptions& value) noexcept {
            HaylenPhysics2DBodies2DPushOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.keepsAsleep = value.keepsAsleep;
            return result;
        }
        [[nodiscard]] static PushOptions fromC(const HaylenPhysics2DBodies2DPushOptions& value) noexcept {
            PushOptions result;
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.keepsAsleep = value.keepsAsleep;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Bodies2D";

    Bodies2DClient() = default;
    explicit Bodies2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DBodies2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Bodies2DClient::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) const {
        HaylenPhysics2DBodies2DBodyOfNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfNode(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "findOfNode");
        return Bodies2DClient::BodyOfNode::fromC(result);
    }

    [[nodiscard]] Bodies2DClient::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics2DBodies2DNodeOfBody result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findNode(self, world, body, &result, failure.getError());
        failure.check(code, kName, "findNode");
        return Bodies2DClient::NodeOfBody::fromC(result);
    }

    [[nodiscard]] Simulation2DClient::BodyTransform getTransform(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics2DSimulation2DBodyTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTransform(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getTransform");
        return Simulation2DClient::BodyTransform::fromC(result);
    }

    void setTransform(HaylenHandle world, HaylenHandle body, const Simulation2DClient::BodyTransform& transform) const {
        const HaylenPhysics2DSimulation2DBodyTransform transformValue = Simulation2DClient::BodyTransform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, world, body, &transformValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    void moveTo(HaylenHandle world, HaylenHandle body, const Simulation2DClient::BodyTransform& transform, float seconds) const {
        const HaylenPhysics2DSimulation2DBodyTransform transformValue = Simulation2DClient::BodyTransform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveTo(self, world, body, &transformValue, seconds, failure.getError());
        failure.check(code, kName, "moveTo");
    }

    [[nodiscard]] haylen::math::Vec2 getLinearVelocity(HaylenHandle world, HaylenHandle body) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLinearVelocity(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getLinearVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setLinearVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLinearVelocity(self, world, body, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setLinearVelocity");
    }

    [[nodiscard]] float getAngularVelocity(HaylenHandle world, HaylenHandle body) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAngularVelocity(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getAngularVelocity");
        return result;
    }

    void setAngularVelocity(HaylenHandle world, HaylenHandle body, float velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAngularVelocity(self, world, body, velocity, failure.getError());
        failure.check(code, kName, "setAngularVelocity");
    }

    [[nodiscard]] haylen::math::Vec2 getVelocityAt(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 point) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVelocityAt(self, world, body, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "getVelocityAt");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Bodies2DClient::Mass getMass(HaylenHandle world, HaylenHandle body) const {
        HaylenPhysics2DBodies2DMass result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMass(self, world, body, &result, failure.getError());
        failure.check(code, kName, "getMass");
        return Bodies2DClient::Mass::fromC(result);
    }

    void applyForce(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 force, const Bodies2DClient::PushOptions& options) const {
        const HaylenPhysics2DBodies2DPushOptions optionsValue = Bodies2DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyForce(self, world, body, haylen::core::ContractValues::toC(force), &optionsValue, failure.getError());
        failure.check(code, kName, "applyForce");
    }

    void applyImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 impulse, const Bodies2DClient::PushOptions& options) const {
        const HaylenPhysics2DBodies2DPushOptions optionsValue = Bodies2DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyImpulse(self, world, body, haylen::core::ContractValues::toC(impulse), &optionsValue, failure.getError());
        failure.check(code, kName, "applyImpulse");
    }

    void applyTorque(HaylenHandle world, HaylenHandle body, float torque, const Bodies2DClient::PushOptions& options) const {
        const HaylenPhysics2DBodies2DPushOptions optionsValue = Bodies2DClient::PushOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyTorque(self, world, body, torque, &optionsValue, failure.getError());
        failure.check(code, kName, "applyTorque");
    }

    void applyAngularImpulse(HaylenHandle world, HaylenHandle body, float impulse) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyAngularImpulse(self, world, body, impulse, failure.getError());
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

    [[nodiscard]] Bodies2DClient::BodyOfNode fromInstance(HaylenInstance instance) const {
        HaylenPhysics2DBodies2DBodyOfNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Bodies2DClient::BodyOfNode::fromC(result);
    }

  private:
    const HaylenPhysics2DBodies2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
