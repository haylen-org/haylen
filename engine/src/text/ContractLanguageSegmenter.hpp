#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/text/LanguageSegmenter.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"

namespace haylen::text {

// A language segmenter that a plugin or a script adds through `haylen.text.LanguageSegmenters`, which reads the text in UTF-8 with places in bytes. A function that it answers with `unsupported`, such as a method that a script leaves out, changes nothing and is not asked again. A place that is no start of a code point throws `std::runtime_error`, since text cut there would break a letter.
class ContractLanguageSegmenter final : public LanguageSegmenter {
  public:
    explicit ContractLanguageSegmenter(LanguageSegmenterClient segmenter) noexcept : client(segmenter) {}

    void segmentScripts(std::u32string_view text, std::span<std::uint32_t> scripts) override;
    void segmentCharacters(std::u32string_view text, std::vector<bool>& starts) override;

    // The end of the text keeps the break that the engine gave it, whether the segmenter lists it or not.
    void segmentLines(std::u32string_view text, std::string_view language, std::span<Segmenter::Break> breaks) override;

  private:
    // A part of the text in one script, whose tag a sink copies out of the text of the segmenter.
    struct ScriptRun {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::string script;
    };

    struct LineBreak {
        std::uint32_t offset = 0;
        LanguageSegmenterClient::BreakKind kind = LanguageSegmenterClient::BreakKind::Allowed;
    };

    [[nodiscard]] static LanguageSegmenterClient::BreakKind toKind(Segmenter::Break value) noexcept;
    [[nodiscard]] static Segmenter::Break toBreak(LanguageSegmenterClient::BreakKind kind) noexcept;
    [[nodiscard]] static std::string writeTag(std::uint32_t tag);
    [[nodiscard]] static std::uint32_t readTag(std::string_view script);
    static void collectScript(void* user, const void* item);
    static void collectStart(void* user, const void* item);
    static void collectBreak(void* user, const void* item);

    // Asks a function of the segmenter unless it answered `unsupported` before, and returns whether what it wrote replaces what was found.
    template <std::invocable<> Function> [[nodiscard]] static bool ask(bool& supported, Function&& function);

    // Writes the text in UTF-8 with the offset of every code point and of the end.
    void encode(std::u32string_view text);

    // Returns the index of the code point that starts at an offset, or the count of code points for the end of the text.
    [[nodiscard]] std::size_t findCodePoint(std::uint32_t offset) const;

    LanguageSegmenterClient client;
    std::string encoded;
    std::vector<std::uint32_t> offsets;
    bool changesScripts = true;
    bool changesCharacters = true;
    bool changesLines = true;
};

} // namespace haylen::text
