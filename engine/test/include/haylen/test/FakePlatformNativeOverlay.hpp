// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `81b8f44c83ea058b7df552dc7596f539d4372938efe8c658c05c3410788afb0b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeOverlayProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.NativeOverlay`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeOverlay final : public haylen::platform::NativeOverlayProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::NativeOverlayClient::Frame& frame)> update;
        std::function<haylen::platform::GpuSurface()> getSurface;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::platform::NativeOverlayClient::Frame& frame) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(frame);
        }
    }

    [[nodiscard]] haylen::platform::GpuSurface getSurface() noexcept override {
        calls.emplace_back("getSurface");
        if (answers.getSurface) {
            return answers.getSurface();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
