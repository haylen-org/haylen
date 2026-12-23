#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "haylen/text/LanguageSegmenter.hpp"
#include "haylen/text/Segmenter.hpp"

namespace haylen::text {

// The language segmenter of the engine for Thai, which writes no spaces between words, so the Unicode rules never break its runs. A line may also break between the phrases that `PhraseBreaker` finds, where a character starts.
class ThaiSegmenter final : public LanguageSegmenter {
  public:
    void segmentLines(std::u32string_view text, std::string_view language, std::span<Segmenter::Break> breaks) override;

  private:
    std::vector<char> workspace;
    std::vector<bool> characters;
};

} // namespace haylen::text
