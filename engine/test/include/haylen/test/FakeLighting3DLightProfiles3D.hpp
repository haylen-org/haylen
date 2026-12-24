// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `4b555856bd8bfe4393d574c41909b0e3f1672154d9efe3b0be050fd86be3ed0a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/lighting/LightProfiles3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lighting3d.LightProfiles3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLighting3DLightProfiles3D final : public haylen::lighting3d::LightProfiles3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::lighting3d::LightProfiles3DClient::Options& options)> create;
        std::function<HaylenHandle(HaylenOwner owner, std::string_view text, std::string_view name)> read;
        std::function<HaylenInstance(HaylenHandle profile)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle profile)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::lighting3d::LightProfiles3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle read(HaylenOwner owner, std::string_view text, std::string_view name) override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(owner, text, name);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle profile) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(profile);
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

    void release(HaylenHandle profile) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(profile);
        }
    }
};

} // namespace haylen::test
