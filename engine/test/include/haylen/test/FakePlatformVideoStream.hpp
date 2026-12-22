// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `789201f7aa080ba0845d49824b3017fdebd4e83c046f8a21ae05aa56d78bc13d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/VideoStreamProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.VideoStream`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformVideoStream final : public haylen::platform::VideoStreamProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::VideoStreamClient::Frame& frame)> push;
        std::function<void(const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released)> pushGpuFrame;
        std::function<bool(haylen::gpu::FrameKind kind, haylen::gpu::FrameFormat format)> importsGpuFrames;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void push(const haylen::platform::VideoStreamClient::Frame& frame) override {
        calls.emplace_back("push");
        if (answers.push) {
            answers.push(frame);
        }
    }

    void pushGpuFrame(const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) override {
        calls.emplace_back("pushGpuFrame");
        if (answers.pushGpuFrame) {
            answers.pushGpuFrame(frame, timestamp, released);
            return;
        }
        haylen::core::ContractCallback(released).release();
    }

    [[nodiscard]] bool importsGpuFrames(haylen::gpu::FrameKind kind, haylen::gpu::FrameFormat format) noexcept override {
        calls.emplace_back("importsGpuFrames");
        if (answers.importsGpuFrames) {
            return answers.importsGpuFrames(kind, format);
        }
        return {};
    }
};

} // namespace haylen::test
