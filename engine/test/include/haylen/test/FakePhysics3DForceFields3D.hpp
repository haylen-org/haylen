// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `3da8a50b14ff208ae2a4503654402a79d06126c3fc2dc05c33c9eec29153dd9a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/ForceFields3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.ForceFields3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DForceFields3D final : public haylen::physics3d::ForceFields3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::ForceFields3DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::ForceFields3DClient::Options& options)> add;
        std::function<void(HaylenHandle field, const haylen::physics3d::ForceFields3DClient::Options& options)> configure;
        std::function<haylen::physics3d::ForceFields3DClient::State(HaylenHandle field)> getState;
        std::function<void(HaylenHandle field)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::ForceFields3DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::ForceFields3DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void configure(HaylenHandle field, const haylen::physics3d::ForceFields3DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(field, options);
        }
    }

    [[nodiscard]] haylen::physics3d::ForceFields3DClient::State getState(HaylenHandle field) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(field);
        }
        return {};
    }

    void remove(HaylenHandle field) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(field);
        }
    }
};

} // namespace haylen::test
