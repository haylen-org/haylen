// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b25f3b1efc5b4a7a2afca9f281b79dfd7918cf878bfb7a4c25545813911bbf11`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/ReloadHandlerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.ReloadHandler`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformReloadHandler final : public haylen::platform::ReloadHandlerProvider {
  public:
    struct Answers {
        std::function<haylen::platform::ReloadHandlerClient::Result(std::string_view path)> reload;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::ReloadHandlerClient::Result reload(std::string_view path) override {
        calls.emplace_back("reload");
        if (answers.reload) {
            return answers.reload(path);
        }
        return {};
    }
};

} // namespace haylen::test
