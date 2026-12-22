// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `30e6d9c62c580fd35abb697936cfe60da46bb8a25eb90020965772e81aca08b5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/LinksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Links`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformLinks final : public haylen::platform::LinksProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view identifier, std::string_view url)> forward;
        std::function<void(std::string_view identifier)> listen;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool forward(std::string_view identifier, std::string_view url) noexcept override {
        calls.emplace_back("forward");
        if (answers.forward) {
            return answers.forward(identifier, url);
        }
        return {};
    }

    void listen(std::string_view identifier) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(identifier);
        }
    }
};

} // namespace haylen::test
