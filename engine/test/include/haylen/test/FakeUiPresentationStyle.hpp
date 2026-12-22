// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `1deaddae70fb2815b9d5e4eb8f0361997c33902460aad5b045feca10b13f64ea`.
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
        return {};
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
