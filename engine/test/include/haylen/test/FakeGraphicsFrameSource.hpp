// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `937cd9eed58e878c498c4d575b1d98a31c825ab09e3c9ee30f0c139e2fa2e882`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/FrameSourceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.FrameSource`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsFrameSource final : public haylen::graphics::FrameSourceProvider {
  public:
    struct Answers {
        std::function<void(const haylen::graphics::FrameSourceClient::Frame& frame)> beginFrame;
        std::function<void()> closeEntry;
        std::function<void()> prepare;
        std::function<void()> upload;
        std::function<bool()> readsScreen;
        std::function<void(std::uint64_t entry)> renderOffscreen;
        std::function<void(std::uint64_t entry, const haylen::graphics::FrameSourceClient::Pass& pass)> composite;
        std::function<void()> endFrame;
        std::function<haylen::graphics::FrameSourceClient::Stats()> getStats;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void beginFrame(const haylen::graphics::FrameSourceClient::Frame& frame) override {
        calls.emplace_back("beginFrame");
        if (answers.beginFrame) {
            answers.beginFrame(frame);
        }
    }

    void closeEntry() override {
        calls.emplace_back("closeEntry");
        if (answers.closeEntry) {
            answers.closeEntry();
        }
    }

    void prepare() override {
        calls.emplace_back("prepare");
        if (answers.prepare) {
            answers.prepare();
        }
    }

    void upload() override {
        calls.emplace_back("upload");
        if (answers.upload) {
            answers.upload();
        }
    }

    [[nodiscard]] bool readsScreen() noexcept override {
        calls.emplace_back("readsScreen");
        if (answers.readsScreen) {
            return answers.readsScreen();
        }
        return {};
    }

    void renderOffscreen(std::uint64_t entry) override {
        calls.emplace_back("renderOffscreen");
        if (answers.renderOffscreen) {
            answers.renderOffscreen(entry);
        }
    }

    void composite(std::uint64_t entry, const haylen::graphics::FrameSourceClient::Pass& pass) override {
        calls.emplace_back("composite");
        if (answers.composite) {
            answers.composite(entry, pass);
        }
    }

    void endFrame() noexcept override {
        calls.emplace_back("endFrame");
        if (answers.endFrame) {
            answers.endFrame();
        }
    }

    [[nodiscard]] haylen::graphics::FrameSourceClient::Stats getStats() noexcept override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats();
        }
        return {};
    }
};

} // namespace haylen::test
