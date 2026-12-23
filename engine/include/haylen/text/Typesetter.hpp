#pragma once

#include <cstdint>
#include <memory>

#include "haylen/text/LanguageSegmenters.hpp"
#include "haylen/text/Shapers.hpp"

namespace haylen::text {

// The rules that fonts lay text out with beyond those of the engine: the shapers and the language segmenters that apps and plugins add. The fonts of the font library share one, so a rule reaches every text of the app, and a font made without one follows the engine alone.
class Typesetter final {
  public:
    [[nodiscard]] Shapers& getShapers() noexcept {
        return shapers;
    }
    [[nodiscard]] LanguageSegmenters& getSegmenters() noexcept {
        return segmenters;
    }

    // Returns the language segmenters of a typesetter, which keep the typesetter alive.
    [[nodiscard]] static std::shared_ptr<const LanguageSegmenters> shareSegmenters(const std::shared_ptr<Typesetter>& typesetter) noexcept {
        return {typesetter, &typesetter->segmenters};
    }

    // Grows whenever a rule starts or stops answering, so text laid out before lays out again.
    [[nodiscard]] std::uint64_t getRevision() const {
        return shapers.getRevision() + segmenters.getRevision();
    }

  private:
    Shapers shapers;
    LanguageSegmenters segmenters;
};

} // namespace haylen::text
