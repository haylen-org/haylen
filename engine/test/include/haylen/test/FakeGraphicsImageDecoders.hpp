// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `08cc4106796e43a10fc94d68dd080d006c5f536da310f710331d30b864042086`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/ImageDecodersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.ImageDecoders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsImageDecoders final : public haylen::graphics::ImageDecodersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::graphics::ImageDecoderClient decoder, HaylenOwner owner)> add;
        std::function<void(HaylenHandle decoder)> remove;
        std::function<haylen::graphics::ImageDecoderClient::Size(std::span<const std::byte> file)> measure;
        std::function<void(std::span<const std::byte> file, varn_dataview* target)> decode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::graphics::ImageDecoderClient decoder, HaylenOwner owner) override {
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
