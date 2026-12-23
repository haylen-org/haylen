// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `14b8b7b126b720bd67645adbdc5e4ab319a13039e0eba35b7f5291c8fe39ad59`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/FontFormatProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.FontFormat`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextFontFormat final : public haylen::text::FontFormatProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<bool(std::span<const std::byte> file)> recognizes;
        std::function<haylen::text::FontFormatClient::Kind(std::span<const std::byte> file)> getKind;
        std::function<void(std::span<const std::byte> file, HaylenSink chunks)> unpack;
        std::function<haylen::text::FontFaceClient(std::span<const std::byte> file, std::uint32_t index)> open;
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

    [[nodiscard]] haylen::text::FontFormatClient::Kind getKind(std::span<const std::byte> file) override {
        calls.emplace_back("getKind");
        if (answers.getKind) {
            return answers.getKind(file);
        }
        return {};
    }

    void unpack(std::span<const std::byte> file, HaylenSink chunks) override {
        calls.emplace_back("unpack");
        if (answers.unpack) {
            answers.unpack(file, chunks);
        }
    }

    [[nodiscard]] haylen::text::FontFaceClient open(std::span<const std::byte> file, std::uint32_t index) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file, index);
        }
        return {};
    }
};

} // namespace haylen::test
