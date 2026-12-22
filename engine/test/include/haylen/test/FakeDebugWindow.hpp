// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `ad25dd92d9927c396385298adf7d3f10f0f2585d9a66ca81bfe5c73a170fd818`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/WindowProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.Window`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugWindow final : public haylen::debug::WindowProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getTitle;
        std::function<bool()> isShown;
        std::function<std::uint64_t()> getRevision;
        std::function<std::string_view()> getBody;
        std::function<void(std::string_view node, std::string_view event)> hear;
        std::function<void()> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getTitle() noexcept override {
        calls.emplace_back("getTitle");
        if (answers.getTitle) {
            return answers.getTitle();
        }
        return {};
    }

    [[nodiscard]] bool isShown() noexcept override {
        calls.emplace_back("isShown");
        if (answers.isShown) {
            return answers.isShown();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getRevision() noexcept override {
        calls.emplace_back("getRevision");
        if (answers.getRevision) {
            return answers.getRevision();
        }
        return {};
    }

    [[nodiscard]] std::string_view getBody() override {
        calls.emplace_back("getBody");
        if (answers.getBody) {
            return answers.getBody();
        }
        return {};
    }

    void hear(std::string_view node, std::string_view event) override {
        calls.emplace_back("hear");
        if (answers.hear) {
            answers.hear(node, event);
        }
    }

    void close() noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close();
        }
    }
};

} // namespace haylen::test
