// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `80a922ea0989cbd83e3facec9387a0e8e42edbfb423aceb928fa4d75c9cf541e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/ScreenOpenerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.ScreenOpener`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformScreenOpener final : public haylen::platform::ScreenOpenerProvider {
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

    void cancel(std::uint64_t id) noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(id);
        }
    }
};

} // namespace haylen::test
