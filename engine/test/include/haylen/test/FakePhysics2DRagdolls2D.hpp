// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `bea66f564b2bf3e2d37b6829c3809a0ea1be70024e714f34b360e8d2486bee66`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Ragdolls2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Ragdolls2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DRagdolls2D final : public haylen::physics2d::Ragdolls2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::Ragdolls2DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Ragdolls2DClient::Options& options)> add;
        std::function<void(HaylenHandle world, HaylenHandle ragdoll)> remove;
        std::function<void(HaylenHandle world, HaylenSink ragdolls)> listRagdolls;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle body)> findOfBody;
        std::function<haylen::physics2d::Ragdolls2DClient::PartState(HaylenHandle world, HaylenHandle ragdoll, haylen::physics2d::Ragdolls2DClient::Part part)> getPart;
        std::function<float(HaylenHandle world, HaylenHandle ragdoll)> getMass;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle ragdoll)> getInstance;
        std::function<haylen::physics2d::Ragdolls2DClient::RagdollOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::Ragdolls2DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Ragdolls2DClient::Options& options) override {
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

    [[nodiscard]] haylen::physics2d::Ragdolls2DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, haylen::physics2d::Ragdolls2DClient::Part part) override {
        calls.emplace_back("getPart");
        if (answers.getPart) {
            return answers.getPart(world, ragdoll, part);
        }
        return {};
    }

    [[nodiscard]] float getMass(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("getMass");
        if (answers.getMass) {
            return answers.getMass(world, ragdoll);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, ragdoll);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Ragdolls2DClient::RagdollOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
