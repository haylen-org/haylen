// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `62b596891289f6608790e9510a73049be9eea7638b95df9186f6e580d5ea483b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backend2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.Backend2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DBackend2D final : public haylen::physics2d::Backend2DProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<haylen::physics2d::PhysicsCapabilities2D()> getCapabilities;
        std::function<haylen::physics2d::Simulation2DClient(const haylen::physics2d::Simulation2DClient::Settings& options)> createSimulation;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::PhysicsCapabilities2D getCapabilities() noexcept override {
        calls.emplace_back("getCapabilities");
        if (answers.getCapabilities) {
            return answers.getCapabilities();
        }
        return haylen::physics2d::Backend2DProvider::getCapabilities();
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient createSimulation(const haylen::physics2d::Simulation2DClient::Settings& options) override {
        calls.emplace_back("createSimulation");
        if (answers.createSimulation) {
            return answers.createSimulation(options);
        }
        return {};
    }
};

} // namespace haylen::test
