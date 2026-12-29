// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a248dc4281a916e4665c3bc2b9e58d4feda7b5475e65d89536f2305fddbc2710`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfigProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.AppConfig`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreAppConfig final : public haylen::core::AppConfigProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view plugin)> getSettings;
        std::function<std::string_view(std::string_view name)> getSection;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getSettings(std::string_view plugin) noexcept override {
        calls.emplace_back("getSettings");
        if (answers.getSettings) {
            return answers.getSettings(plugin);
        }
        return {};
    }

    [[nodiscard]] std::string_view getSection(std::string_view name) noexcept override {
        calls.emplace_back("getSection");
        if (answers.getSection) {
            return answers.getSection(name);
        }
        return {};
    }
};

} // namespace haylen::test
