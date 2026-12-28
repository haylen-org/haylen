// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `ab0284a1bb591b2a96b3f1caa269a90be3bda9a363ebb2e2b4c3647ea570d6ae`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.FontFace`, which calls the table of its provider. One face of a font file whose format holds its glyphs in a way of its own, which a `FontFormat` opens. Every length is in font units, with y pointing up from the baseline, and the glyph 0 is the glyph of missing characters. Any thread calls a face, so what it holds never changes, and the engine lets it go once with `release`.
class FontFaceClient final {
  public:
    // What a segment of an outline draws from the end of the segment before it.
    enum class Curve : std::uint32_t {
        Move,
        Line,
        Quadratic,
        Cubic,
    };

    // The size of the face and the heights of its lines.
    struct Metrics {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FACE_METRICS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFace.Metrics";

        std::int32_t unitsPerEm{};
        std::uint32_t glyphCount{};
        std::int32_t ascender{};
        std::int32_t descender{};
        std::int32_t lineGap{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFaceMetrics toC(const Metrics& value) noexcept {
            HaylenTextFontFaceMetrics result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.unitsPerEm = value.unitsPerEm;
            result.glyphCount = value.glyphCount;
            result.ascender = value.ascender;
            result.descender = value.descender;
            result.lineGap = value.lineGap;
            return result;
        }
        [[nodiscard]] static Metrics fromC(const HaylenTextFontFaceMetrics& value) noexcept {
            Metrics result;
            result.unitsPerEm = value.unitsPerEm;
            result.glyphCount = value.glyphCount;
            result.ascender = value.ascender;
            result.descender = value.descender;
            result.lineGap = value.lineGap;
            result.next = value.header.next;
            return result;
        }
    };

    // The measures of a glyph.
    struct Glyph {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FACE_GLYPH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFace.Glyph";

        std::int32_t advance{};
        std::int32_t left{};
        std::int32_t bottom{};
        std::int32_t right{};
        std::int32_t top{};
        bool colored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFaceGlyph toC(const Glyph& value) noexcept {
            HaylenTextFontFaceGlyph result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.advance = value.advance;
            result.left = value.left;
            result.bottom = value.bottom;
            result.right = value.right;
            result.top = value.top;
            result.colored = value.colored;
            return result;
        }
        [[nodiscard]] static Glyph fromC(const HaylenTextFontFaceGlyph& value) noexcept {
            Glyph result;
            result.advance = value.advance;
            result.left = value.left;
            result.bottom = value.bottom;
            result.right = value.right;
            result.top = value.top;
            result.colored = value.colored;
            result.next = value.header.next;
            return result;
        }
    };

    // One segment of an outline.
    struct Segment {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FACE_SEGMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFace.Segment";

        FontFaceClient::Curve curve{};
        haylen::math::Vec2 to{};
        haylen::math::Vec2 first{};
        haylen::math::Vec2 second{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFaceSegment toC(const Segment& value) noexcept {
            HaylenTextFontFaceSegment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.curve = static_cast<std::uint32_t>(value.curve);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.first = haylen::core::ContractValues::toC(value.first);
            result.second = haylen::core::ContractValues::toC(value.second);
            return result;
        }
        [[nodiscard]] static Segment fromC(const HaylenTextFontFaceSegment& value) noexcept {
            Segment result;
            result.curve = static_cast<FontFaceClient::Curve>(value.curve);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.first = haylen::core::ContractValues::fromC(value.first);
            result.second = haylen::core::ContractValues::fromC(value.second);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.FontFace";

    FontFaceClient() = default;
    explicit FontFaceClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextFontFaceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getMetrics == nullptr) {
            return "the function \"getMetrics\"";
        }
        if (table->findGlyph == nullptr) {
            return "the function \"findGlyph\"";
        }
        if (table->measure == nullptr) {
            return "the function \"measure\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        if (table->drawOutline == nullptr && table->paint == nullptr) {
            return "one of the functions \"drawOutline\" and \"paint\"";
        }
        return {};
    }

    [[nodiscard]] FontFaceClient::Metrics getMetrics() const {
        HaylenTextFontFaceMetrics result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMetrics(self, &result, failure.getError());
        failure.check(code, kName, "getMetrics");
        return FontFaceClient::Metrics::fromC(result);
    }

    [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findGlyph(self, codePoint, &result, failure.getError());
        failure.check(code, kName, "findGlyph");
        return result;
    }

    [[nodiscard]] FontFaceClient::Glyph measure(std::uint32_t glyph) const {
        HaylenTextFontFaceGlyph result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->measure(self, glyph, &result, failure.getError());
        failure.check(code, kName, "measure");
        return FontFaceClient::Glyph::fromC(result);
    }

    void drawOutline(std::uint32_t glyph, HaylenSink segments) const {
        if (table->drawOutline == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The face draws no outlines, so every glyph that it draws is a colored one.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawOutline(self, glyph, segments, failure.getError());
        failure.check(code, kName, "drawOutline");
    }

    void paint(std::uint32_t glyph, std::int32_t width, std::int32_t height, varn_dataview* target) const {
        if (table->paint == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The face paints no colored glyphs.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paint(self, glyph, width, height, target, failure.getError());
        failure.check(code, kName, "paint");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenTextFontFaceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::FontFaceClient::Curve> : EnumTable<haylen::text::FontFaceClient::Curve> {
    static constexpr std::array<Entry, 4> kNames{{{"move", Value::Move}, {"line", Value::Line}, {"quadratic", Value::Quadratic}, {"cubic", Value::Cubic}}};
};

} // namespace haylen::core
