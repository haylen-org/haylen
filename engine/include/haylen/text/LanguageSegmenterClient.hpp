// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `66a8b51fead8e08b6db4c5e03e09c1e719b9bb204986de663fe141cfc22abbea`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.LanguageSegmenter`, which calls the table of its provider. Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, and either returns false to leave it as it is or writes the whole list that replaces it and returns true. Every place is an offset in bytes of the UTF-8 text, at the start of a code point.
class LanguageSegmenterClient final {
  public:
    // What a line may do at a place of the text.
    enum class BreakKind : std::uint32_t {
        Overflow,
        Allowed,
        Mandatory,
        Hyphenated,
    };

    // A part of the text in one script.
    struct ScriptRun {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_LANGUAGE_SEGMENTER_SCRIPT_RUN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.LanguageSegmenter.ScriptRun";

        std::uint32_t from{};
        std::uint32_t to{};
        std::string_view script{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextLanguageSegmenterScriptRun toC(const ScriptRun& value) noexcept {
            HaylenTextLanguageSegmenterScriptRun result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.from = value.from;
            result.to = value.to;
            result.script = haylen::core::ContractValues::toC(value.script);
            return result;
        }
        [[nodiscard]] static ScriptRun fromC(const HaylenTextLanguageSegmenterScriptRun& value) noexcept {
            ScriptRun result;
            result.from = value.from;
            result.to = value.to;
            result.script = haylen::core::ContractValues::fromC(value.script);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a character that a person sees starts, a letter with its marks or a whole emoji sequence, which a caret and a cut never split.
    struct CharacterStart {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_LANGUAGE_SEGMENTER_CHARACTER_START_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.LanguageSegmenter.CharacterStart";

        std::uint32_t offset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextLanguageSegmenterCharacterStart toC(const CharacterStart& value) noexcept {
            HaylenTextLanguageSegmenterCharacterStart result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offset = value.offset;
            return result;
        }
        [[nodiscard]] static CharacterStart fromC(const HaylenTextLanguageSegmenterCharacterStart& value) noexcept {
            CharacterStart result;
            result.offset = value.offset;
            result.next = value.header.next;
            return result;
        }
    };

    // A place where a line may end and the next one start.
    struct LineBreak {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_LANGUAGE_SEGMENTER_LINE_BREAK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.LanguageSegmenter.LineBreak";

        std::uint32_t offset{};
        LanguageSegmenterClient::BreakKind kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextLanguageSegmenterLineBreak toC(const LineBreak& value) noexcept {
            HaylenTextLanguageSegmenterLineBreak result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offset = value.offset;
            result.kind = static_cast<std::uint32_t>(value.kind);
            return result;
        }
        [[nodiscard]] static LineBreak fromC(const HaylenTextLanguageSegmenterLineBreak& value) noexcept {
            LineBreak result;
            result.offset = value.offset;
            result.kind = static_cast<LanguageSegmenterClient::BreakKind>(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.LanguageSegmenter";

    LanguageSegmenterClient() = default;
    explicit LanguageSegmenterClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextLanguageSegmenterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->segmentScripts == nullptr && table->segmentCharacters == nullptr && table->segmentLines == nullptr) {
            return "one of the functions \"segmentScripts\", \"segmentCharacters\" and \"segmentLines\"";
        }
        return {};
    }

    [[nodiscard]] bool segmentScripts(std::string_view text, std::span<const HaylenTextLanguageSegmenterScriptRun> found, HaylenSink runs) const {
        if (table->segmentScripts == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->segmentScripts(self, haylen::core::ContractValues::toC(text), found.data(), found.size(), runs, &result, failure.getError());
        failure.check(code, kName, "segmentScripts");
        return result;
    }

    [[nodiscard]] bool segmentCharacters(std::string_view text, std::span<const HaylenTextLanguageSegmenterCharacterStart> found, HaylenSink starts) const {
        if (table->segmentCharacters == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->segmentCharacters(self, haylen::core::ContractValues::toC(text), found.data(), found.size(), starts, &result, failure.getError());
        failure.check(code, kName, "segmentCharacters");
        return result;
    }

    [[nodiscard]] bool segmentLines(std::string_view text, std::string_view language, std::span<const HaylenTextLanguageSegmenterLineBreak> found, HaylenSink breaks) const {
        if (table->segmentLines == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->segmentLines(self, haylen::core::ContractValues::toC(text), haylen::core::ContractValues::toC(language), found.data(), found.size(), breaks, &result, failure.getError());
        failure.check(code, kName, "segmentLines");
        return result;
    }

  private:
    const HaylenTextLanguageSegmenterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::LanguageSegmenterClient::BreakKind> : EnumTable<haylen::text::LanguageSegmenterClient::BreakKind> {
    static constexpr std::array<Entry, 4> kNames{{{"overflow", Value::Overflow}, {"allowed", Value::Allowed}, {"mandatory", Value::Mandatory}, {"hyphenated", Value::Hyphenated}}};
};

} // namespace haylen::core
