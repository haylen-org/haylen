#include "haylen/text/Font.hpp"

#include <utility>

#include "haylen/text/Typesetter.hpp"
#include "text/LayoutCache.hpp"

namespace haylen::text {

debug::ObjectCounter& Font::counter = *new debug::ObjectCounter("Font", debug::ObjectCounter::Kind::Native);

Font::Font(Metrics fontMetrics, std::shared_ptr<Typesetter> shared) : metrics(fontMetrics), typesetter(shared ? std::move(shared) : std::make_shared<Typesetter>()), layouts(std::make_unique<LayoutCache>(nullptr, this, Typesetter::shareSegmenters(typesetter))), rulesRevision(typesetter->getRevision()) {}

Font::~Font() = default;

void Font::change(Metrics value) noexcept {
    metrics = value;
    layouts->clear();
    ++revision;
}

std::uint64_t Font::getRevision() const {
    return revision + typesetter->getRevision();
}

float Font::getLineHeight(float size) const noexcept {
    return metrics.lineHeight * size / metrics.nativeSize;
}

float Font::getAscent(float size) const noexcept {
    return metrics.ascent * size / metrics.nativeSize;
}

float Font::getCapHeight(float size) const noexcept {
    return metrics.capHeight * size / metrics.nativeSize;
}

float Font::getCounterWidth(float size) const noexcept {
    return metrics.counter * size / metrics.nativeSize;
}

float Font::toDistance(float pixels, float size) const noexcept {
    if (metrics.spread <= 0.0F) {
        return 0.0F;
    }

    // The field falls from 1 to 0 across twice the spread at the native size, with the edge at 0.5.
    return pixels * metrics.nativeSize / size / (metrics.spread * 2.0F);
}

std::shared_ptr<const Layout> Font::layout(std::string_view text, const Style& style) {
    if (const std::uint64_t rules = typesetter->getRevision(); rules != rulesRevision) {
        rulesRevision = rules;
        layouts->clear();
    }

    return layouts->layout(text, style);
}

Font::Place Font::place(const Layout::Glyph& glyph) {
    return {.page = &getPage(glyph.page), .source = glyph.source};
}

void Font::finish(const Layout&) {}

math::Vec2 Font::measure(std::string_view text, const Style& style) {
    return layout(text, style)->size * style.scale;
}

} // namespace haylen::text
