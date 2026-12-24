// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `4980014407112421d37e775f66396eec87f1793493a70bd1287dd69cf1fbcb38`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/particles/Module2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.particles2d.Module2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles2DModule2D final : public haylen::particles2d::Module2DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::particles2d::Module2DClient::Step& step)> update;
        std::function<std::span<const std::byte>()> getKernel;
        std::function<std::string_view()> getKernelProgram;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::particles2d::Module2DClient::Step& step) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(step);
        }
    }

    [[nodiscard]] std::span<const std::byte> getKernel() noexcept override {
        calls.emplace_back("getKernel");
        if (answers.getKernel) {
            return answers.getKernel();
        }
        return {};
    }

    [[nodiscard]] std::string_view getKernelProgram() noexcept override {
        calls.emplace_back("getKernelProgram");
        if (answers.getKernelProgram) {
            return answers.getKernelProgram();
        }
        return {};
    }
};

} // namespace haylen::test
