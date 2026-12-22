// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a294e467c02864780edd2d16db6f8308efd97ec4e3b52598fe790775f8d34f17`.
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
        std::function<std::string_view(std::string_view name)> getSection;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getSection(std::string_view name) noexcept override {
        calls.emplace_back("getSection");
        if (answers.getSection) {
            return answers.getSection(name);
        }
        return {};
    }
};

} // namespace haylen::test
