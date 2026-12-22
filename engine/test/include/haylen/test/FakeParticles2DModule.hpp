// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `043a51287ccf2ea2489a983e51e08c12cb63213c99e367ae24a7726a0c6a9a1f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/particles/ModuleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.particles2d.Module`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles2DModule final : public haylen::particles2d::ModuleProvider {
  public:
    struct Answers {
        std::function<void(const haylen::particles2d::ModuleClient::Step& step)> update;
        std::function<std::span<const std::byte>()> getKernel;
        std::function<std::string_view()> getKernelProgram;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::particles2d::ModuleClient::Step& step) override {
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
