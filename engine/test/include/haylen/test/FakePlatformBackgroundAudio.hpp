// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6102699211cc6b8692c69247c1c391ebde7cf7b2e97fd478824678e1103d895c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.BackgroundAudio`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBackgroundAudio final : public haylen::platform::BackgroundAudioProvider {
  public:
    struct Answers {
        std::function<bool()> isDeclared;
        std::function<void(bool value)> setEnabled;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isDeclared() noexcept override {
        calls.emplace_back("isDeclared");
        if (answers.isDeclared) {
            return answers.isDeclared();
        }
        return {};
    }

    void setEnabled(bool value) noexcept override {
        calls.emplace_back("setEnabled");
        if (answers.setEnabled) {
            answers.setEnabled(value);
        }
    }
};

} // namespace haylen::test
