// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `c404eb39bb1bfa6bdd83649d96edb7d2ae0e42733e17396547b0c3bda5fa171b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Bodies2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Bodies2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DBodies2D final : public haylen::physics2d::Bodies2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::Bodies2DClient::BodyOfNode(std::uint64_t tree, std::uint64_t node)> findOfNode;
        std::function<haylen::physics2d::Bodies2DClient::NodeOfBody(HaylenHandle world, HaylenHandle body)> findNode;
        std::function<haylen::physics2d::Simulation2DClient::BodyTransform(HaylenHandle world, HaylenHandle body)> getTransform;
        std::function<void(HaylenHandle world, HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& transform)> setTransform;
        std::function<void(HaylenHandle world, HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, float seconds)> moveTo;
        std::function<haylen::math::Vec2(HaylenHandle world, HaylenHandle body)> getLinearVelocity;
        std::function<void(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 velocity)> setLinearVelocity;
        std::function<float(HaylenHandle world, HaylenHandle body)> getAngularVelocity;
        std::function<void(HaylenHandle world, HaylenHandle body, float velocity)> setAngularVelocity;
        std::function<haylen::math::Vec2(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 point)> getVelocityAt;
        std::function<haylen::physics2d::Bodies2DClient::Mass(HaylenHandle world, HaylenHandle body)> getMass;
        std::function<void(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 force, const haylen::physics2d::Bodies2DClient::PushOptions& options)> applyForce;
        std::function<void(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 impulse, const haylen::physics2d::Bodies2DClient::PushOptions& options)> applyImpulse;
        std::function<void(HaylenHandle world, HaylenHandle body, float torque, const haylen::physics2d::Bodies2DClient::PushOptions& options)> applyTorque;
        std::function<void(HaylenHandle world, HaylenHandle body, float impulse)> applyAngularImpulse;
        std::function<bool(HaylenHandle world, HaylenHandle body)> isAwake;
        std::function<void(HaylenHandle world, HaylenHandle body)> wake;
        std::function<void(HaylenHandle world, HaylenHandle body)> sleep;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle body)> getInstance;
        std::function<haylen::physics2d::Bodies2DClient::BodyOfNode(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::Bodies2DClient::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("findOfNode");
        if (answers.findOfNode) {
            return answers.findOfNode(tree, node);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Bodies2DClient::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("findNode");
        if (answers.findNode) {
            return answers.findNode(world, body);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::BodyTransform getTransform(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("getTransform");
        if (answers.getTransform) {
            return answers.getTransform(world, body);
        }
        return {};
    }

    void setTransform(HaylenHandle world, HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& transform) override {
        calls.emplace_back("setTransform");
        if (answers.setTransform) {
            answers.setTransform(world, body, transform);
        }
    }

    void moveTo(HaylenHandle world, HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, float seconds) override {
        calls.emplace_back("moveTo");
        if (answers.moveTo) {
            answers.moveTo(world, body, transform, seconds);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getLinearVelocity(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("getLinearVelocity");
        if (answers.getLinearVelocity) {
            return answers.getLinearVelocity(world, body);
        }
        return {};
    }

    void setLinearVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 velocity) override {
        calls.emplace_back("setLinearVelocity");
        if (answers.setLinearVelocity) {
            answers.setLinearVelocity(world, body, velocity);
        }
    }

    [[nodiscard]] float getAngularVelocity(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("getAngularVelocity");
        if (answers.getAngularVelocity) {
            return answers.getAngularVelocity(world, body);
        }
        return {};
    }

    void setAngularVelocity(HaylenHandle world, HaylenHandle body, float velocity) override {
        calls.emplace_back("setAngularVelocity");
        if (answers.setAngularVelocity) {
            answers.setAngularVelocity(world, body, velocity);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getVelocityAt(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 point) override {
        calls.emplace_back("getVelocityAt");
        if (answers.getVelocityAt) {
            return answers.getVelocityAt(world, body, point);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Bodies2DClient::Mass getMass(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("getMass");
        if (answers.getMass) {
            return answers.getMass(world, body);
        }
        return {};
    }

    void applyForce(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 force, const haylen::physics2d::Bodies2DClient::PushOptions& options) override {
        calls.emplace_back("applyForce");
        if (answers.applyForce) {
            answers.applyForce(world, body, force, options);
        }
    }

    void applyImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 impulse, const haylen::physics2d::Bodies2DClient::PushOptions& options) override {
        calls.emplace_back("applyImpulse");
        if (answers.applyImpulse) {
            answers.applyImpulse(world, body, impulse, options);
        }
    }

    void applyTorque(HaylenHandle world, HaylenHandle body, float torque, const haylen::physics2d::Bodies2DClient::PushOptions& options) override {
        calls.emplace_back("applyTorque");
        if (answers.applyTorque) {
            answers.applyTorque(world, body, torque, options);
        }
    }

    void applyAngularImpulse(HaylenHandle world, HaylenHandle body, float impulse) override {
        calls.emplace_back("applyAngularImpulse");
        if (answers.applyAngularImpulse) {
            answers.applyAngularImpulse(world, body, impulse);
        }
    }

    [[nodiscard]] bool isAwake(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("isAwake");
        if (answers.isAwake) {
            return answers.isAwake(world, body);
        }
        return {};
    }

    void wake(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("wake");
        if (answers.wake) {
            answers.wake(world, body);
        }
    }

    void sleep(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("sleep");
        if (answers.sleep) {
            answers.sleep(world, body);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, body);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Bodies2DClient::BodyOfNode fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
