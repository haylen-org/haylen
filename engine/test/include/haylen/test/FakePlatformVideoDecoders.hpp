// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fc81c7a41a51234722104aac441e965bf03b97e1a915c54c925653ababadb1f3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/VideoDecodersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.VideoDecoders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformVideoDecoders final : public haylen::platform::VideoDecodersProvider {
  public:
    struct Answers {
        std::function<haylen::platform::VideoDecoderClient(haylen::io::PackageReaderClient file, std::string_view path)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::VideoDecoderClient open(haylen::io::PackageReaderClient file, std::string_view path) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file, path);
        }
        return {};
    }
};

} // namespace haylen::test
