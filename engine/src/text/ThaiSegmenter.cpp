#include "text/ThaiSegmenter.hpp"

#include <cstddef>

#include "text/PhraseBreaker.hpp"

namespace haylen::text {

void ThaiSegmenter::segmentLines(std::u32string_view text, std::string_view, std::span<Segmenter::Break> breaks) {
    characters.clear();
    std::size_t begin = 0;
    while (begin < text.size()) {
        if (!PhraseBreaker::isThai(text[begin])) {
            ++begin;
            continue;
        }

        std::size_t end = begin + 1;
        while (end < text.size() && PhraseBreaker::isThai(text[end])) {
            ++end;
        }

        if (characters.empty()) {
            Segmenter::findUnicodeCharacters(text, workspace, characters);
        }

        const std::vector<bool> phrases = PhraseBreaker::findThaiPhrases(text.substr(begin, end - begin));
        for (std::size_t offset = 1; offset < phrases.size(); ++offset) {
            const std::size_t index = begin + offset;
            if (phrases[offset] && characters[index] && breaks[index - 1] == Segmenter::Break::Never) {
                breaks[index - 1] = Segmenter::Break::Allowed;
            }
        }

        begin = end;
    }
}

} // namespace haylen::text
