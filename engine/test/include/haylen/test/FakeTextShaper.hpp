// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `4a96ed5204e4182f9db1abe3cab33d399be691f07f6090fbcca225bcb2723c26`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/ShaperProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.Shaper`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextShaper final : public haylen::text::ShaperProvider {
  public:
    struct Answers {
        std::function<bool(const haylen::text::ShaperClient::Font& font, const haylen::text::ShaperClient::Run& run, HaylenSink glyphs)> shape;
        std::function<void(std::uint64_t font)> releaseFont;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool shape(const haylen::text::ShaperClient::Font& font, const haylen::text::ShaperClient::Run& run, HaylenSink glyphs) override {
        calls.emplace_back("shape");
        if (answers.shape) {
            return answers.shape(font, run, glyphs);
        }
        return {};
    }

    void releaseFont(std::uint64_t font) noexcept override {
        calls.emplace_back("releaseFont");
        if (answers.releaseFont) {
            answers.releaseFont(font);
            return;
        }
        haylen::text::ShaperProvider::releaseFont(font);
    }
};

} // namespace haylen::test
