// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `c79cff9ff11890670a0321b42b024c152020d32dacf70ea551f26a5cec9d26b7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/ImageDecoderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.ImageDecoder`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsImageDecoder final : public haylen::graphics::ImageDecoderProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<bool(std::span<const std::byte> file)> recognizes;
        std::function<haylen::graphics::ImageDecoderClient::Size(std::span<const std::byte> file)> measure;
        std::function<void(std::span<const std::byte> file, varn_dataview* target)> decode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listExtensions(HaylenSink extensions) noexcept override {
        calls.emplace_back("listExtensions");
        if (answers.listExtensions) {
            answers.listExtensions(extensions);
        }
    }

    [[nodiscard]] bool recognizes(std::span<const std::byte> file) override {
        calls.emplace_back("recognizes");
        if (answers.recognizes) {
            return answers.recognizes(file);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics::ImageDecoderClient::Size measure(std::span<const std::byte> file) override {
        calls.emplace_back("measure");
        if (answers.measure) {
            return answers.measure(file);
        }
        return {};
    }

    void decode(std::span<const std::byte> file, varn_dataview* target) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            answers.decode(file, target);
        }
    }
};

} // namespace haylen::test
