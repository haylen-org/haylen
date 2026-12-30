// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `90ce86325eee3d254d0d9603da9f9329adc234a6760c742db06858a70aaa1594`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Module3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.particles3d.Module3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DModule3D final : public haylen::particles3d::Module3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::particles3d::Module3DClient::Step& step)> update;
        std::function<std::span<const std::byte>()> getKernel;
        std::function<std::string_view()> getKernelProgram;
        std::function<void(HaylenSink options)> listOptions;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::particles3d::Module3DClient::Step& step) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(step);
            return;
        }
        haylen::particles3d::Module3DProvider::update(step);
    }

    [[nodiscard]] std::span<const std::byte> getKernel() noexcept override {
        calls.emplace_back("getKernel");
        if (answers.getKernel) {
            return answers.getKernel();
        }
        return haylen::particles3d::Module3DProvider::getKernel();
    }

    [[nodiscard]] std::string_view getKernelProgram() noexcept override {
        calls.emplace_back("getKernelProgram");
        if (answers.getKernelProgram) {
            return answers.getKernelProgram();
        }
        return haylen::particles3d::Module3DProvider::getKernelProgram();
    }

    void listOptions(HaylenSink options) noexcept override {
        calls.emplace_back("listOptions");
        if (answers.listOptions) {
            answers.listOptions(options);
            return;
        }
        haylen::particles3d::Module3DProvider::listOptions(options);
    }
};

} // namespace haylen::test
