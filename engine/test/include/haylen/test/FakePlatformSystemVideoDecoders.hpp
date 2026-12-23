// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9ef426cc686b869b8cec974a7b7f5757db50f71b361133d76b868411e69cffd0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SystemVideoDecodersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.SystemVideoDecoders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSystemVideoDecoders final : public haylen::platform::SystemVideoDecodersProvider {
  public:
    struct Answers {
        std::function<haylen::platform::VideoReaderClient(haylen::io::PackageReaderClient file, std::string_view path)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file, path);
        }
        return {};
    }
};

} // namespace haylen::test
