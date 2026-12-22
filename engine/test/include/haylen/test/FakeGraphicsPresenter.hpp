// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `1b5e3c3c116873842fee1d6a74b79cfcb89fca73e1b98aa89b9c4e6c689af122`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/PresenterProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.Presenter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsPresenter final : public haylen::graphics::PresenterProvider {
  public:
    struct Answers {
        std::function<haylen::graphics::PresenterClient::Needs()> getNeeds;
        std::function<void(haylen::graphics::PresenterClient::FrameMarker marker, std::uint64_t frame)> mark;
        std::function<void(std::uint64_t frame)> beforeInputSample;
        std::function<void(const haylen::graphics::PresenterClient::Frame& frame)> present;
        std::function<void(std::uint64_t image, std::int32_t surface)> presentImage;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics::PresenterClient::Needs getNeeds() noexcept override {
        calls.emplace_back("getNeeds");
        if (answers.getNeeds) {
            return answers.getNeeds();
        }
        return {};
    }

    void mark(haylen::graphics::PresenterClient::FrameMarker marker, std::uint64_t frame) noexcept override {
        calls.emplace_back("mark");
        if (answers.mark) {
            answers.mark(marker, frame);
        }
    }

    void beforeInputSample(std::uint64_t frame) override {
        calls.emplace_back("beforeInputSample");
        if (answers.beforeInputSample) {
            answers.beforeInputSample(frame);
        }
    }

    void present(const haylen::graphics::PresenterClient::Frame& frame) override {
        calls.emplace_back("present");
        if (answers.present) {
            answers.present(frame);
        }
    }

    void presentImage(std::uint64_t image, std::int32_t surface) override {
        calls.emplace_back("presentImage");
        if (answers.presentImage) {
            answers.presentImage(image, surface);
        }
    }
};

} // namespace haylen::test
