// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `31a9a506b592fca233c309b69bd50bef7a8e0bb43ab29c1aa43a63d54cbd2cb3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/ForceFields2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.ForceFields2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DForceFields2D final : public haylen::physics2d::ForceFields2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::ForceFields2DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::ForceFields2DClient::Options& options)> add;
        std::function<void(HaylenHandle field, const haylen::physics2d::ForceFields2DClient::Options& options)> configure;
        std::function<haylen::physics2d::ForceFields2DClient::State(HaylenHandle field)> getState;
        std::function<void(HaylenHandle field)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::ForceFields2DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::ForceFields2DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void configure(HaylenHandle field, const haylen::physics2d::ForceFields2DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(field, options);
        }
    }

    [[nodiscard]] haylen::physics2d::ForceFields2DClient::State getState(HaylenHandle field) override {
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
