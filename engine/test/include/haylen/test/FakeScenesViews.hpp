// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `188826d2236b492c6a6c490a43b53d5f04ba109db8ce26b34c8ad72cb3cdc9ae`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/ViewsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.scenes.Views`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesViews final : public haylen::scenes::ViewsProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getCount;
        std::function<haylen::scenes::ViewsClient::View(std::uint32_t index)> beginView;
        std::function<void(std::uint32_t index)> endView;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }

    [[nodiscard]] haylen::scenes::ViewsClient::View beginView(std::uint32_t index) override {
        calls.emplace_back("beginView");
        if (answers.beginView) {
            return answers.beginView(index);
        }
        return {};
    }

    void endView(std::uint32_t index) override {
        calls.emplace_back("endView");
        if (answers.endView) {
            answers.endView(index);
        }
    }
};

} // namespace haylen::test
