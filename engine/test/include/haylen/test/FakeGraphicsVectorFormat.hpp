// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `80264dbf93450cbc20a6973362c10917ae7f455cb7787d2dbf8cdcc770b5a3b0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/VectorFormatProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.VectorFormat`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVectorFormat final : public haylen::graphics::VectorFormatProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<bool(std::span<const std::byte> file)> recognizes;
        std::function<haylen::graphics::VectorPictureClient(std::span<const std::byte> file)> open;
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

    [[nodiscard]] haylen::graphics::VectorPictureClient open(std::span<const std::byte> file) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file);
        }
        return {};
    }
};

} // namespace haylen::test
