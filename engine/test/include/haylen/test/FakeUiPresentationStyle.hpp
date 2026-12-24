// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `e0c58f50d2c50db5cd6d2d3f57fecd75191fff25b992c19bca628f6b7e3c300b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/PresentationStyleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.PresentationStyle`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiPresentationStyle final : public haylen::ui::PresentationStyleProvider {
  public:
    struct Answers {
        std::function<haylen::ui::PresentationStyleClient::Traits()> describe;
        std::function<std::string_view(const haylen::ui::PresentationStyleClient::Frame& frame)> adapt;
        std::function<haylen::ui::PresentationStyleClient::Layout(const haylen::ui::PresentationStyleClient::Frame& frame)> layout;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::ui::PresentationStyleClient::Traits describe() override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe();
        }
        return {};
    }

    [[nodiscard]] std::string_view adapt(const haylen::ui::PresentationStyleClient::Frame& frame) override {
        calls.emplace_back("adapt");
        if (answers.adapt) {
            return answers.adapt(frame);
        }
        return haylen::ui::PresentationStyleProvider::adapt(frame);
    }

    [[nodiscard]] haylen::ui::PresentationStyleClient::Layout layout(const haylen::ui::PresentationStyleClient::Frame& frame) override {
        calls.emplace_back("layout");
        if (answers.layout) {
            return answers.layout(frame);
        }
        return {};
    }
};

} // namespace haylen::test
