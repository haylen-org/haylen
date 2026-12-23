#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/text/Segmenter.hpp"

namespace haylen::text {

// Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, one value for each code point, and changes it in place, and a segmenter overrides only the ones it has rules for. It runs on the frame thread.
class LanguageSegmenter {
  public:
    LanguageSegmenter() = default;
    virtual ~LanguageSegmenter() = default;

    LanguageSegmenter(const LanguageSegmenter&) = delete;
    LanguageSegmenter& operator=(const LanguageSegmenter&) = delete;

    // Changes the ISO 15924 tag of the script of every code point, which picks the rules of its shaping.
    virtual void segmentScripts(std::u32string_view, std::span<std::uint32_t>) {}

    // Changes whether a character that a person sees, a letter with its marks or an emoji sequence, starts at every code point.
    virtual void segmentCharacters(std::u32string_view, std::vector<bool>&) {}

    // Changes what a line may do after every code point, in the language that the text was given, which is empty without one.
    virtual void segmentLines(std::u32string_view, std::string_view, std::span<Segmenter::Break>) {}
};

} // namespace haylen::text
