#include "haylen/text/LanguageSegmenters.hpp"

#include <stdexcept>
#include <utility>

#include "text/ThaiSegmenter.hpp"

namespace haylen::text {

LanguageSegmenters::LanguageSegmenters() {
    static_cast<void>(add(std::make_shared<ThaiSegmenter>(), {}));
}

core::Connection LanguageSegmenters::add(std::shared_ptr<LanguageSegmenter> segmenter, core::Lifetime owner) {
    if (!segmenter) {
        throw std::invalid_argument("Text needs a language segmenter to add.");
    }

    return segmenters.add(std::move(segmenter), std::move(owner));
}

void LanguageSegmenters::segmentScripts(std::u32string_view text, std::span<std::uint32_t> scripts) const {
    segmenters.forEach([&](LanguageSegmenter& segmenter) { segmenter.segmentScripts(text, scripts); });
}

void LanguageSegmenters::segmentCharacters(std::u32string_view text, std::vector<bool>& starts) const {
    segmenters.forEach([&](LanguageSegmenter& segmenter) { segmenter.segmentCharacters(text, starts); });
}

void LanguageSegmenters::segmentLines(std::u32string_view text, std::string_view language, std::span<Segmenter::Break> breaks) const {
    segmenters.forEach([&](LanguageSegmenter& segmenter) { segmenter.segmentLines(text, language, breaks); });
}

} // namespace haylen::text
