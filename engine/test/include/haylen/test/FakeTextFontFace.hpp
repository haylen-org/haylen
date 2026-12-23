// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `f9361513d9afcd478818c53a946d0129b12634fca2168e7967cc2ed031d56e2f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/FontFaceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.FontFace`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextFontFace final : public haylen::text::FontFaceProvider {
  public:
    struct Answers {
        std::function<haylen::text::FontFaceClient::Metrics()> getMetrics;
        std::function<std::uint32_t(char32_t codePoint)> findGlyph;
        std::function<haylen::text::FontFaceClient::Glyph(std::uint32_t glyph)> measure;
        std::function<void(std::uint32_t glyph, HaylenSink segments)> drawOutline;
        std::function<void(std::uint32_t glyph, std::int32_t width, std::int32_t height, varn_dataview* target)> paint;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::text::FontFaceClient::Metrics getMetrics() override {
        calls.emplace_back("getMetrics");
        if (answers.getMetrics) {
            return answers.getMetrics();
        }
        return {};
    }

    [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) override {
        calls.emplace_back("findGlyph");
        if (answers.findGlyph) {
            return answers.findGlyph(codePoint);
        }
        return {};
    }

    [[nodiscard]] haylen::text::FontFaceClient::Glyph measure(std::uint32_t glyph) override {
        calls.emplace_back("measure");
        if (answers.measure) {
            return answers.measure(glyph);
        }
        return {};
    }

    void drawOutline(std::uint32_t glyph, HaylenSink segments) override {
        calls.emplace_back("drawOutline");
        if (answers.drawOutline) {
            answers.drawOutline(glyph, segments);
        }
    }

    void paint(std::uint32_t glyph, std::int32_t width, std::int32_t height, varn_dataview* target) override {
        calls.emplace_back("paint");
        if (answers.paint) {
            answers.paint(glyph, width, height, target);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
