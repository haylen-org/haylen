// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `b3f589d2223f2298ae81b6c69a7d8dcce66056a743871d3f28a39e7fcf3f554b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/SettingsSectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.storage.SettingsSection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSettingsSection final : public haylen::storage::SettingsSectionProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view stored)> capture;
        std::function<void(std::string_view stored)> apply;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view capture(std::string_view stored) override {
        calls.emplace_back("capture");
        if (answers.capture) {
            return answers.capture(stored);
        }
        return {};
    }

    void apply(std::string_view stored) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(stored);
        }
    }
};

} // namespace haylen::test
