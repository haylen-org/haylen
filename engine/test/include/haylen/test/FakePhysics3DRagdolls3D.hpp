// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `eda4b529bba59510738efdce2af6c91e7333553936e27dd336253681205d1b61`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Ragdolls3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Ragdolls3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DRagdolls3D final : public haylen::physics3d::Ragdolls3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::Ragdolls3DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Ragdolls3DClient::Options& options)> add;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll)> remove;
        std::function<void(HaylenHandle world, HaylenSink ragdolls)> listRagdolls;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle body)> findOfBody;
        std::function<std::uint64_t(HaylenHandle world, HaylenHandle ragdoll)> getPartCount;
        std::function<haylen::physics3d::Ragdolls3DClient::PartState(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index)> getPart;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones)> getBones;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const haylen::physics3d::BodyTransform3D& placement)> setPose;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const haylen::physics3d::BodyTransform3D& placement, float seconds)> moveToPose;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values)> driveToPose;
        std::function<haylen::physics3d::BodyTransform3D(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values)> readPose;
        std::function<bool(HaylenHandle world, HaylenHandle ragdoll)> isKinematic;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll)> makeKinematic;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll)> makeDynamic;
        std::function<float(HaylenHandle world, HaylenHandle ragdoll)> getMotorStrength;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, float strength)> setMotorStrength;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight)> joinAnimator;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle ragdoll)> getInstance;
        std::function<haylen::physics3d::Ragdolls3DClient::RagdollOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::Ragdolls3DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Ragdolls3DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void remove(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(world, ragdoll);
        }
    }

    void listRagdolls(HaylenHandle world, HaylenSink ragdolls) override {
        calls.emplace_back("listRagdolls");
        if (answers.listRagdolls) {
            answers.listRagdolls(world, ragdolls);
        }
    }

    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("findOfBody");
        if (answers.findOfBody) {
            return answers.findOfBody(world, body);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getPartCount(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("getPartCount");
        if (answers.getPartCount) {
            return answers.getPartCount(world, ragdoll);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Ragdolls3DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index) override {
        calls.emplace_back("getPart");
        if (answers.getPart) {
            return answers.getPart(world, ragdoll, index);
        }
        return {};
    }

    void getBones(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones) override {
        calls.emplace_back("getBones");
        if (answers.getBones) {
            answers.getBones(world, ragdoll, bones);
        }
    }

    void setPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const haylen::physics3d::BodyTransform3D& placement) override {
        calls.emplace_back("setPose");
        if (answers.setPose) {
            answers.setPose(world, ragdoll, values, placement);
        }
    }

    void moveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const haylen::physics3d::BodyTransform3D& placement, float seconds) override {
        calls.emplace_back("moveToPose");
        if (answers.moveToPose) {
            answers.moveToPose(world, ragdoll, values, placement, seconds);
        }
    }

    void driveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) override {
        calls.emplace_back("driveToPose");
        if (answers.driveToPose) {
            answers.driveToPose(world, ragdoll, values);
        }
    }

    [[nodiscard]] haylen::physics3d::BodyTransform3D readPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) override {
        calls.emplace_back("readPose");
        if (answers.readPose) {
            return answers.readPose(world, ragdoll, values);
        }
        return {};
    }

    [[nodiscard]] bool isKinematic(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("isKinematic");
        if (answers.isKinematic) {
            return answers.isKinematic(world, ragdoll);
        }
        return {};
    }

    void makeKinematic(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("makeKinematic");
        if (answers.makeKinematic) {
            answers.makeKinematic(world, ragdoll);
        }
    }

    void makeDynamic(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("makeDynamic");
        if (answers.makeDynamic) {
            answers.makeDynamic(world, ragdoll);
        }
    }

    [[nodiscard]] float getMotorStrength(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("getMotorStrength");
        if (answers.getMotorStrength) {
            return answers.getMotorStrength(world, ragdoll);
        }
        return {};
    }

    void setMotorStrength(HaylenHandle world, HaylenHandle ragdoll, float strength) override {
        calls.emplace_back("setMotorStrength");
        if (answers.setMotorStrength) {
            answers.setMotorStrength(world, ragdoll, strength);
        }
    }

    void joinAnimator(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight) override {
        calls.emplace_back("joinAnimator");
        if (answers.joinAnimator) {
            answers.joinAnimator(world, ragdoll, tree, node, name, weight);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, ragdoll);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Ragdolls3DClient::RagdollOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
