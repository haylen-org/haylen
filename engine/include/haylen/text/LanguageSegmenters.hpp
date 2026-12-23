#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"
#include "haylen/text/LanguageSegmenter.hpp"
#include "haylen/text/Segmenter.hpp"

namespace haylen::text {

// The language segmenters of the text of the engine, which plugins of any language reach as the registry `haylen.text.LanguageSegmenters` of the contract and scripts through `text.addLanguageSegmenter`. They change what the Unicode rules find in the order they were added, after the one of the engine, which breaks Thai between its phrases. They run on the frame thread.
class LanguageSegmenters final {
  public:
    LanguageSegmenters();

    LanguageSegmenters(const LanguageSegmenters&) = delete;
    LanguageSegmenters& operator=(const LanguageSegmenters&) = delete;

    // Adds a segmenter until its owner ends or the connection is disconnected, and text that is laid out already is laid out again. Throws `std::invalid_argument` for no segmenter.
    core::Connection add(std::shared_ptr<LanguageSegmenter> segmenter, core::Lifetime owner);

    void segmentScripts(std::u32string_view text, std::span<std::uint32_t> scripts) const;
    void segmentCharacters(std::u32string_view text, std::vector<bool>& starts) const;
    void segmentLines(std::u32string_view text, std::string_view language, std::span<Segmenter::Break> breaks) const;

    // Grows whenever a segmenter starts or stops answering.
    [[nodiscard]] std::uint64_t getRevision() const {
        return segmenters.getRevision();
    }

  private:
    core::OwnedList<LanguageSegmenter> segmenters;
};

} // namespace haylen::text
