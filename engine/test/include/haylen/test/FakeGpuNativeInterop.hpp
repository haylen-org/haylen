// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d859a278cacf67f7885a0a980406e4f6fdc5286b56e32313b222c9dc754b59d9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/NativeInteropProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.gpu.NativeInterop`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuNativeInterop final : public haylen::gpu::NativeInteropProvider {
  public:
    struct Answers {
        std::function<haylen::gpu::NativeHandles()> getHandles;
        std::function<haylen::gpu::NativeInteropClient::Image(std::uint64_t image)> getImage;
        std::function<haylen::gpu::NativeInteropClient::Buffer(std::uint64_t buffer)> getBuffer;
        std::function<haylen::gpu::NativeInteropClient::Scope(std::span<const HaylenGpuNativeInteropUse> uses)> beginScope;
        std::function<void(std::span<const HaylenGpuNativeInteropUse> left)> endScope;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::gpu::NativeHandles getHandles() noexcept override {
        calls.emplace_back("getHandles");
        if (answers.getHandles) {
            return answers.getHandles();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Image getImage(std::uint64_t image) override {
        calls.emplace_back("getImage");
        if (answers.getImage) {
            return answers.getImage(image);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Buffer getBuffer(std::uint64_t buffer) override {
        calls.emplace_back("getBuffer");
        if (answers.getBuffer) {
            return answers.getBuffer(buffer);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Scope beginScope(std::span<const HaylenGpuNativeInteropUse> uses) override {
        calls.emplace_back("beginScope");
        if (answers.beginScope) {
            return answers.beginScope(uses);
        }
        return {};
    }

    void endScope(std::span<const HaylenGpuNativeInteropUse> left) override {
        calls.emplace_back("endScope");
        if (answers.endScope) {
            answers.endScope(left);
        }
    }
};

} // namespace haylen::test
