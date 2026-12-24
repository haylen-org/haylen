// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9961f5179c147db73be9a3d9d16534acde245e417a8ed04fa2f18b6267cc12ba`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/NoticesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Notices`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNotices final : public haylen::platform::NoticesProvider {
  public:
    struct Answers {
        std::function<void(std::string_view file, HaylenCallback contents)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void read(std::string_view file, HaylenCallback contents) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(file, contents);
            return;
        }
        haylen::core::ContractCallback(contents).release();
    }
};

} // namespace haylen::test
