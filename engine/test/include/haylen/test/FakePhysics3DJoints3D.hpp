// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a4341dd4635693062e8bd77661d8a1bb010d7568c9eff3d3a5deba1489fd05c2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Joints3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Joints3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DJoints3D final : public haylen::physics3d::Joints3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Joints3DClient::Options& options)> add;
        std::function<void(HaylenHandle world, HaylenHandle joint)> remove;
        std::function<void(HaylenHandle world, HaylenHandle body, HaylenSink joints)> listJoints;
        std::function<haylen::physics3d::Simulation3DClient::JointType(HaylenHandle world, HaylenHandle joint)> getType;
        std::function<haylen::physics3d::Simulation3DClient::JointBodies(HaylenHandle world, HaylenHandle joint)> getBodies;
        std::function<bool(HaylenHandle world, HaylenHandle joint)> isEnabled;
        std::function<void(HaylenHandle world, HaylenHandle joint)> enable;
        std::function<void(HaylenHandle world, HaylenHandle joint)> disable;
        std::function<std::int32_t(HaylenHandle world, HaylenHandle joint)> getPriority;
        std::function<void(HaylenHandle world, HaylenHandle joint, std::int32_t priority)> setPriority;
        std::function<haylen::physics3d::Simulation3DClient::Load(HaylenHandle world, HaylenHandle joint)> getLoad;
        std::function<haylen::physics3d::Joints3DClient::BreakLimits(HaylenHandle world, HaylenHandle joint)> getBreakLimits;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics3d::Joints3DClient::BreakLimits& limits)> setBreakLimits;
        std::function<float(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which)> getValue;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which, float value)> setValue;
        std::function<void(HaylenHandle world, HaylenHandle joint, float lower, float upper)> setLimits;
        std::function<haylen::physics3d::Simulation3DClient::Spring(HaylenHandle world, HaylenHandle joint)> getLimitSpring;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Spring& spring)> setLimitSpring;
        std::function<haylen::physics3d::Simulation3DClient::Motor(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot)> getMotor;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot, const haylen::physics3d::Simulation3DClient::Motor& motor)> setMotor;
        std::function<haylen::math::Quat(HaylenHandle world, HaylenHandle joint)> getTargetRotation;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::math::Quat rotation)> setTargetRotation;
        std::function<haylen::math::Vec3(HaylenHandle world, HaylenHandle joint)> getTargetAngularVelocity;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::math::Vec3 velocity)> setTargetAngularVelocity;
        std::function<haylen::physics3d::Simulation3DClient::AxisSettings(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis)> getAxis;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis, const haylen::physics3d::Simulation3DClient::AxisSettings& settings)> setAxis;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle joint)> getInstance;
        std::function<haylen::physics3d::Joints3DClient::JointOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Joints3DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void remove(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(world, joint);
        }
    }

    void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) override {
        calls.emplace_back("listJoints");
        if (answers.listJoints) {
            answers.listJoints(world, body, joints);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::JointType getType(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getType");
        if (answers.getType) {
            return answers.getType(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getBodies");
        if (answers.getBodies) {
            return answers.getBodies(world, joint);
        }
        return {};
    }

    [[nodiscard]] bool isEnabled(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("isEnabled");
        if (answers.isEnabled) {
            return answers.isEnabled(world, joint);
        }
        return {};
    }

    void enable(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("enable");
        if (answers.enable) {
            answers.enable(world, joint);
        }
    }

    void disable(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("disable");
        if (answers.disable) {
            answers.disable(world, joint);
        }
    }

    [[nodiscard]] std::int32_t getPriority(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getPriority");
        if (answers.getPriority) {
            return answers.getPriority(world, joint);
        }
        return {};
    }

    void setPriority(HaylenHandle world, HaylenHandle joint, std::int32_t priority) override {
        calls.emplace_back("setPriority");
        if (answers.setPriority) {
            answers.setPriority(world, joint, priority);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getLoad");
        if (answers.getLoad) {
            return answers.getLoad(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Joints3DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getBreakLimits");
        if (answers.getBreakLimits) {
            return answers.getBreakLimits(world, joint);
        }
        return {};
    }

    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const haylen::physics3d::Joints3DClient::BreakLimits& limits) override {
        calls.emplace_back("setBreakLimits");
        if (answers.setBreakLimits) {
            answers.setBreakLimits(world, joint, limits);
        }
    }

    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which) override {
        calls.emplace_back("getValue");
        if (answers.getValue) {
            return answers.getValue(world, joint, which);
        }
        return {};
    }

    void setValue(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which, float value) override {
        calls.emplace_back("setValue");
        if (answers.setValue) {
            answers.setValue(world, joint, which, value);
        }
    }

    void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) override {
        calls.emplace_back("setLimits");
        if (answers.setLimits) {
            answers.setLimits(world, joint, lower, upper);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Spring getLimitSpring(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getLimitSpring");
        if (answers.getLimitSpring) {
            return answers.getLimitSpring(world, joint);
        }
        return {};
    }

    void setLimitSpring(HaylenHandle world, HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Spring& spring) override {
        calls.emplace_back("setLimitSpring");
        if (answers.setLimitSpring) {
            answers.setLimitSpring(world, joint, spring);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot) override {
        calls.emplace_back("getMotor");
        if (answers.getMotor) {
            return answers.getMotor(world, joint, slot);
        }
        return {};
    }

    void setMotor(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot, const haylen::physics3d::Simulation3DClient::Motor& motor) override {
        calls.emplace_back("setMotor");
        if (answers.setMotor) {
            answers.setMotor(world, joint, slot, motor);
        }
    }

    [[nodiscard]] haylen::math::Quat getTargetRotation(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getTargetRotation");
        if (answers.getTargetRotation) {
            return answers.getTargetRotation(world, joint);
        }
        return {};
    }

    void setTargetRotation(HaylenHandle world, HaylenHandle joint, haylen::math::Quat rotation) override {
        calls.emplace_back("setTargetRotation");
        if (answers.setTargetRotation) {
            answers.setTargetRotation(world, joint, rotation);
        }
    }

    [[nodiscard]] haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getTargetAngularVelocity");
        if (answers.getTargetAngularVelocity) {
            return answers.getTargetAngularVelocity(world, joint);
        }
        return {};
    }

    void setTargetAngularVelocity(HaylenHandle world, HaylenHandle joint, haylen::math::Vec3 velocity) override {
        calls.emplace_back("setTargetAngularVelocity");
        if (answers.setTargetAngularVelocity) {
            answers.setTargetAngularVelocity(world, joint, velocity);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::AxisSettings getAxis(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis) override {
        calls.emplace_back("getAxis");
        if (answers.getAxis) {
            return answers.getAxis(world, joint, axis);
        }
        return {};
    }

    void setAxis(HaylenHandle world, HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis, const haylen::physics3d::Simulation3DClient::AxisSettings& settings) override {
        calls.emplace_back("setAxis");
        if (answers.setAxis) {
            answers.setAxis(world, joint, axis, settings);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Joints3DClient::JointOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
