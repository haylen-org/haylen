// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `689163e180733ffa785220d125c9d1100625c2ce1512b6a5ff73261d009eff74`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/GlContextProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GlContext`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGlContext final : public haylen::gpu::GlContextProvider {
  public:
    struct Answers {
        std::function<void()> makeCurrent;
        std::function<void()> swapBuffers;
        std::function<void(std::int32_t value)> setSwapInterval;
        std::function<std::uint64_t(std::string_view name)> getProcAddress;
        std::function<std::int32_t()> getLossCount;
        std::function<std::string_view()> showDisplayP3;
        std::function<haylen::gpu::NativeHandles()> getNativeHandles;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void makeCurrent() override {
        calls.emplace_back("makeCurrent");
        if (answers.makeCurrent) {
            answers.makeCurrent();
        }
    }

    void swapBuffers() override {
        calls.emplace_back("swapBuffers");
        if (answers.swapBuffers) {
            answers.swapBuffers();
        }
    }

    void setSwapInterval(std::int32_t value) override {
        calls.emplace_back("setSwapInterval");
        if (answers.setSwapInterval) {
            answers.setSwapInterval(value);
        }
    }

    [[nodiscard]] std::uint64_t getProcAddress(std::string_view name) override {
        calls.emplace_back("getProcAddress");
        if (answers.getProcAddress) {
            return answers.getProcAddress(name);
        }
        return {};
    }

    [[nodiscard]] std::int32_t getLossCount() noexcept override {
        calls.emplace_back("getLossCount");
        if (answers.getLossCount) {
            return answers.getLossCount();
        }
        return {};
    }

    [[nodiscard]] std::string_view showDisplayP3() override {
        calls.emplace_back("showDisplayP3");
        if (answers.showDisplayP3) {
            return answers.showDisplayP3();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeHandles getNativeHandles() override {
        calls.emplace_back("getNativeHandles");
        if (answers.getNativeHandles) {
            return answers.getNativeHandles();
        }
        return {};
    }
};

} // namespace haylen::test
