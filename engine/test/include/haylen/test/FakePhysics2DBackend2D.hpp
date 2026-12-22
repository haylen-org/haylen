// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `cf1e5d8ada253f765fb48bdbe137e19a6f9b10c21fdc0c9420642df7fb362f22`.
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

    [[nodiscard]] haylen::physics2d::Simulation2DClient createSimulation(const haylen::physics2d::Simulation2DClient::Settings& options) override {
        calls.emplace_back("createSimulation");
        if (answers.createSimulation) {
            return answers.createSimulation(options);
        }
        return {};
    }
};

} // namespace haylen::test
