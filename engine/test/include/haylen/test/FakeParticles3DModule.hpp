// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `fbe98662760f4ae3a8357c0e4aaea43d15fdfbb09ee51034194019119f87e373`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/ModuleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.particles3d.Module`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DModule final : public haylen::particles3d::ModuleProvider {
  public:
    struct Answers {
        std::function<void(const haylen::particles3d::ModuleClient::Step& step)> update;
        std::function<std::span<const std::byte>()> getKernel;
        std::function<std::string_view()> getKernelProgram;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::particles3d::ModuleClient::Step& step) override {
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
