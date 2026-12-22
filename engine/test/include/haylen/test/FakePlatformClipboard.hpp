// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `aa4b0580d71d5ca1193324ef4af3557232c791f960c51cd3c39ab2aec69df996`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/ClipboardProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Clipboard`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformClipboard final : public haylen::platform::ClipboardProvider {
  public:
    struct Answers {
        std::function<void(std::string_view text, HaylenCallback answer)> setText;
        std::function<std::string_view()> getText;
        std::function<void(HaylenCallback contents)> readText;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setText(std::string_view text, HaylenCallback answer) override {
        calls.emplace_back("setText");
        if (answers.setText) {
            answers.setText(text, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    [[nodiscard]] std::string_view getText() noexcept override {
        calls.emplace_back("getText");
        if (answers.getText) {
            return answers.getText();
        }
        return {};
    }

    void readText(HaylenCallback contents) override {
        calls.emplace_back("readText");
        if (answers.readText) {
            answers.readText(contents);
            return;
        }
        haylen::core::ContractCallback(contents).release();
    }
};

} // namespace haylen::test
