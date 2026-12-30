// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `d427212358cb4b901c8e2c2e781330b073c218c55eda81ef803a523047734045`.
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
        std::function<bool()> usesWindowDepth;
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
            return;
        }
        haylen::graphics::FrameSourceProvider::beginFrame(frame);
    }

    void closeEntry() override {
        calls.emplace_back("closeEntry");
        if (answers.closeEntry) {
            answers.closeEntry();
            return;
        }
        haylen::graphics::FrameSourceProvider::closeEntry();
    }

    void prepare() override {
        calls.emplace_back("prepare");
        if (answers.prepare) {
            answers.prepare();
            return;
        }
        haylen::graphics::FrameSourceProvider::prepare();
    }

    void upload() override {
        calls.emplace_back("upload");
        if (answers.upload) {
            answers.upload();
            return;
        }
        haylen::graphics::FrameSourceProvider::upload();
    }

    [[nodiscard]] bool readsScreen() noexcept override {
        calls.emplace_back("readsScreen");
        if (answers.readsScreen) {
            return answers.readsScreen();
        }
        return haylen::graphics::FrameSourceProvider::readsScreen();
    }

    [[nodiscard]] bool usesWindowDepth() noexcept override {
        calls.emplace_back("usesWindowDepth");
        if (answers.usesWindowDepth) {
            return answers.usesWindowDepth();
        }
        return haylen::graphics::FrameSourceProvider::usesWindowDepth();
    }

    void renderOffscreen(std::uint64_t entry) override {
        calls.emplace_back("renderOffscreen");
        if (answers.renderOffscreen) {
            answers.renderOffscreen(entry);
            return;
        }
        haylen::graphics::FrameSourceProvider::renderOffscreen(entry);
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
            return;
        }
        haylen::graphics::FrameSourceProvider::endFrame();
    }

    [[nodiscard]] haylen::graphics::FrameSourceClient::Stats getStats() noexcept override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats();
        }
        return haylen::graphics::FrameSourceProvider::getStats();
    }
};

} // namespace haylen::test
