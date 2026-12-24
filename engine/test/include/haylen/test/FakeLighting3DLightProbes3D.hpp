// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `b2b5436e4d3be730a242bb80ab3c48fb13cb59f3ec61e578d59950a190aef050`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/lighting/LightProbes3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lighting3d.LightProbes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLighting3DLightProbes3D final : public haylen::lighting3d::LightProbes3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::lighting3d::LightProbes3DClient::Options& options)> create;
        std::function<void(HaylenHandle probes, std::uint64_t tree, std::uint64_t node)> setOfComponent;
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenOwner owner)> getOfComponent;
        std::function<HaylenInstance(HaylenHandle probes)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle probes)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::lighting3d::LightProbes3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void setOfComponent(HaylenHandle probes, std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("setOfComponent");
        if (answers.setOfComponent) {
            answers.setOfComponent(probes, tree, node);
        }
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        calls.emplace_back("getOfComponent");
        if (answers.getOfComponent) {
            return answers.getOfComponent(tree, node, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle probes) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(probes);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle probes) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(probes);
        }
    }
};

} // namespace haylen::test
