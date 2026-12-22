// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `13c7d4db2b3bcf9233b446ef64eff87babde53228b290d44f5f69f4dc54d48ee`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/ScreensProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Screens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformScreens final : public haylen::platform::ScreensProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::ScreensClient::Request& request)> open;
        std::function<void(std::uint64_t id)> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void open(const haylen::platform::ScreensClient::Request& request) override {
        calls.emplace_back("open");
        if (answers.open) {
            answers.open(request);
        }
    }

    void cancel(std::uint64_t id) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(id);
        }
    }
};

} // namespace haylen::test
