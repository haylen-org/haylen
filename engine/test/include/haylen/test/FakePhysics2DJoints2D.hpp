// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `7710b8915c8e4f9c1a596c84a99f38cd1a3207352f8d5d9644c29c2fa6dbb120`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Joints2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Joints2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DJoints2D final : public haylen::physics2d::Joints2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Joints2DClient::Options& options)> add;
        std::function<void(HaylenHandle world, HaylenHandle joint)> remove;
        std::function<void(HaylenHandle world, HaylenHandle body, HaylenSink joints)> listJoints;
        std::function<haylen::physics2d::Simulation2DClient::JointType(HaylenHandle world, HaylenHandle joint)> getType;
        std::function<haylen::physics2d::Simulation2DClient::JointBodies(HaylenHandle world, HaylenHandle joint)> getBodies;
        std::function<haylen::physics2d::Simulation2DClient::Load(HaylenHandle world, HaylenHandle joint)> getLoad;
        std::function<haylen::physics2d::Joints2DClient::BreakLimits(HaylenHandle world, HaylenHandle joint)> getBreakLimits;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Joints2DClient::BreakLimits& limits)> setBreakLimits;
        std::function<float(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which)> getValue;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which, float value)> setValue;
        std::function<haylen::math::Vec2(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which)> getVector;
        std::function<void(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which, haylen::math::Vec2 value)> setVector;
        std::function<void(HaylenHandle world, HaylenHandle joint, float lower, float upper)> setLimits;
        std::function<haylen::physics2d::Simulation2DClient::Motor(HaylenHandle world, HaylenHandle joint)> getMotor;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Motor& motor)> setMotor;
        std::function<haylen::physics2d::Simulation2DClient::Spring(HaylenHandle world, HaylenHandle joint)> getSpring;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& spring)> setSpring;
        std::function<haylen::physics2d::Simulation2DClient::Spring(HaylenHandle world, HaylenHandle joint)> getConstraintSpring;
        std::function<void(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& spring)> setConstraintSpring;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle joint)> getInstance;
        std::function<haylen::physics2d::Joints2DClient::JointOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Joints2DClient::Options& options) override {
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

    [[nodiscard]] haylen::physics2d::Simulation2DClient::JointType getType(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getType");
        if (answers.getType) {
            return answers.getType(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getBodies");
        if (answers.getBodies) {
            return answers.getBodies(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getLoad");
        if (answers.getLoad) {
            return answers.getLoad(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Joints2DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getBreakLimits");
        if (answers.getBreakLimits) {
            return answers.getBreakLimits(world, joint);
        }
        return {};
    }

    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Joints2DClient::BreakLimits& limits) override {
        calls.emplace_back("setBreakLimits");
        if (answers.setBreakLimits) {
            answers.setBreakLimits(world, joint, limits);
        }
    }

    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which) override {
        calls.emplace_back("getValue");
        if (answers.getValue) {
            return answers.getValue(world, joint, which);
        }
        return {};
    }

    void setValue(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which, float value) override {
        calls.emplace_back("setValue");
        if (answers.setValue) {
            answers.setValue(world, joint, which, value);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getVector(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which) override {
        calls.emplace_back("getVector");
        if (answers.getVector) {
            return answers.getVector(world, joint, which);
        }
        return {};
    }

    void setVector(HaylenHandle world, HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which, haylen::math::Vec2 value) override {
        calls.emplace_back("setVector");
        if (answers.setVector) {
            answers.setVector(world, joint, which, value);
        }
    }

    void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) override {
        calls.emplace_back("setLimits");
        if (answers.setLimits) {
            answers.setLimits(world, joint, lower, upper);
        }
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getMotor");
        if (answers.getMotor) {
            return answers.getMotor(world, joint);
        }
        return {};
    }

    void setMotor(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Motor& motor) override {
        calls.emplace_back("setMotor");
        if (answers.setMotor) {
            answers.setMotor(world, joint, motor);
        }
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Spring getSpring(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getSpring");
        if (answers.getSpring) {
            return answers.getSpring(world, joint);
        }
        return {};
    }

    void setSpring(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& spring) override {
        calls.emplace_back("setSpring");
        if (answers.setSpring) {
            answers.setSpring(world, joint, spring);
        }
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Spring getConstraintSpring(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getConstraintSpring");
        if (answers.getConstraintSpring) {
            return answers.getConstraintSpring(world, joint);
        }
        return {};
    }

    void setConstraintSpring(HaylenHandle world, HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& spring) override {
        calls.emplace_back("setConstraintSpring");
        if (answers.setConstraintSpring) {
            answers.setConstraintSpring(world, joint, spring);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, joint);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Joints2DClient::JointOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
