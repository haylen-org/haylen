// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `9013d13bdb827b7f1d81508d0faa0773ad467760218f593e9fdd6f452816641d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/VideoDecoderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.VideoDecoder`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVideoDecoder final : public haylen::graphics::VideoDecoderProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<bool(haylen::io::PackageReaderClient file)> recognizes;
        std::function<haylen::platform::VideoReaderClient(haylen::io::PackageReaderClient file, std::string_view path)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listExtensions(HaylenSink extensions) noexcept override {
        calls.emplace_back("listExtensions");
        if (answers.listExtensions) {
            answers.listExtensions(extensions);
        }
    }

    [[nodiscard]] bool recognizes(haylen::io::PackageReaderClient file) override {
        calls.emplace_back("recognizes");
        if (answers.recognizes) {
            return answers.recognizes(file);
        }
        return {};
    }

    [[nodiscard]] haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file, path);
        }
        return {};
    }
};

} // namespace haylen::test
