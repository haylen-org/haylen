// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `0f028eb0f808c8b4dbcc6c5604ae93fa857796868607a740d2cc77d260989105`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/VideoDecodersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.VideoDecoders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVideoDecoders final : public haylen::graphics::VideoDecodersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::graphics::VideoDecoderClient decoder, HaylenOwner owner)> add;
        std::function<void(HaylenHandle decoder)> remove;
        std::function<haylen::platform::VideoReaderClient(haylen::io::PackageReaderClient file, std::string_view path)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::graphics::VideoDecoderClient decoder, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(decoder, owner);
        }
        return {};
    }

    void remove(HaylenHandle decoder) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(decoder);
        }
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
