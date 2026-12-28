// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `7c095e8a6e7e0f44c04938bbfc93d0cfceebc6ba26090dbb36f23089f4822bb1`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.Shaper`, which calls the table of its provider. Turns the letters of runs of text into the glyphs of a font, in place of the shaper of the engine, which `Shapers` holds, such as a shaper of a script with rules of its own or one that uses the text system of the platform.
class ShaperClient final {
  public:
    // The font that draws a run.
    struct Font {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_SHAPER_FONT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Shaper.Font";

        std::uint64_t id{};
        std::span<const std::byte> file{};
        std::uint32_t face{};
        std::uint32_t unitsPerEm{};
        std::uint32_t glyphCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextShaperFont toC(const Font& value) noexcept {
            HaylenTextShaperFont result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.file = haylen::core::ContractValues::toC(value.file);
            result.face = value.face;
            result.unitsPerEm = value.unitsPerEm;
            result.glyphCount = value.glyphCount;
            return result;
        }
        [[nodiscard]] static Font fromC(const HaylenTextShaperFont& value) noexcept {
            Font result;
            result.id = value.id;
            result.file = haylen::core::ContractValues::fromC(value.file);
            result.face = value.face;
            result.unitsPerEm = value.unitsPerEm;
            result.glyphCount = value.glyphCount;
            result.next = value.header.next;
            return result;
        }
    };

    // A run of text in one script, language and direction, inside its paragraph.
    struct Run {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_SHAPER_RUN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Shaper.Run";

        std::span<const uint32_t> text{};
        std::uint32_t begin{};
        std::uint32_t end{};
        std::uint32_t script{};
        std::string_view language{};
        bool rightToLeft{};
        bool ligatures{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextShaperRun toC(const Run& value) noexcept {
            HaylenTextShaperRun result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = value.text.data();
            result.textCount = value.text.size();
            result.begin = value.begin;
            result.end = value.end;
            result.script = value.script;
            result.language = haylen::core::ContractValues::toC(value.language);
            result.rightToLeft = value.rightToLeft;
            result.ligatures = value.ligatures;
            return result;
        }
        [[nodiscard]] static Run fromC(const HaylenTextShaperRun& value) noexcept {
            Run result;
            result.text = value.textCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.text, value.textCount);
            result.begin = value.begin;
            result.end = value.end;
            result.script = value.script;
            result.language = haylen::core::ContractValues::fromC(value.language);
            result.rightToLeft = value.rightToLeft;
            result.ligatures = value.ligatures;
            result.next = value.header.next;
            return result;
        }
    };

    // A glyph of a shaped run, with its lengths in font units and y pointing up.
    struct Glyph {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_SHAPER_GLYPH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Shaper.Glyph";

        std::uint32_t glyph{};
        std::uint32_t cluster{};
        float advance{};
        haylen::math::Vec2 offset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextShaperGlyph toC(const Glyph& value) noexcept {
            HaylenTextShaperGlyph result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.glyph = value.glyph;
            result.cluster = value.cluster;
            result.advance = value.advance;
            result.offset = haylen::core::ContractValues::toC(value.offset);
            return result;
        }
        [[nodiscard]] static Glyph fromC(const HaylenTextShaperGlyph& value) noexcept {
            Glyph result;
            result.glyph = value.glyph;
            result.cluster = value.cluster;
            result.advance = value.advance;
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.Shaper";

    ShaperClient() = default;
    explicit ShaperClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextShaperTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->shape == nullptr) {
            return "the function \"shape\"";
        }
        return {};
    }

    [[nodiscard]] bool shape(const ShaperClient::Font& font, const ShaperClient::Run& run, HaylenSink glyphs) const {
        const HaylenTextShaperFont fontValue = ShaperClient::Font::toC(font);
        const HaylenTextShaperRun runValue = ShaperClient::Run::toC(run);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shape(self, &fontValue, &runValue, glyphs, &result, failure.getError());
        failure.check(code, kName, "shape");
        return result;
    }

    void releaseFont(std::uint64_t font) const noexcept {
        if (table->releaseFont == nullptr) {
            return;
        }
        table->releaseFont(self, font);
    }

  private:
    const HaylenTextShaperTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
