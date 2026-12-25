#include "text/LayoutCache.hpp"

#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "math/ColorCheck.hpp"
#include "text/Fit.hpp"

namespace haylen::text {

LayoutCache::LayoutCache(const FontFamily* textFamily, Font* textFont, std::shared_ptr<const LanguageSegmenters> segmenters) : family(textFamily), font(textFont), workspace(std::move(segmenters)) {}

std::size_t LayoutCache::KeyHash::operator()(const Key& key) const noexcept {
    std::size_t hash = std::hash<std::string_view>{}(key.text);
    for (const std::size_t part : {std::hash<float>{}(key.size), std::hash<float>{}(key.maxWidth), std::hash<float>{}(key.maxHeight), std::hash<float>{}(key.minScale), std::hash<float>{}(key.lineSpacing), std::hash<std::string_view>{}(key.language), static_cast<std::size_t>(key.lineHeight) << 14U | static_cast<std::size_t>(key.balance) << 12U | static_cast<std::size_t>(key.code) << 11U | static_cast<std::size_t>(key.ligatures) << 10U | static_cast<std::size_t>(key.underline) << 9U | static_cast<std::size_t>(key.strike) << 8U | static_cast<std::size_t>(key.wrap) << 7U | static_cast<std::size_t>(key.align) << 4U | static_cast<std::size_t>(key.direction) << 2U | static_cast<std::size_t>(key.bold) << 1U | static_cast<std::size_t>(key.italic)}) {
        hash ^= part + std::size_t{0x9E3779B9U} + (hash << 6U) + (hash >> 2U);
    }

    return hash;
}

LayoutCache::Key LayoutCache::makeKey(std::string_view text, const Style& style) noexcept {
    return {.text = text, .size = style.size, .maxWidth = style.maxWidth, .maxHeight = style.maxHeight, .minScale = style.minScale, .wrap = style.wrap, .balance = style.balance, .lineSpacing = style.lineSpacing, .lineHeight = style.lineHeight, .align = style.align, .direction = style.direction, .language = style.language, .bold = style.bold, .italic = style.italic, .underline = style.underline, .strike = style.strike, .ligatures = style.ligatures, .code = style.code};
}

// The most recently used layouts stay, and the one used longest ago makes room for a new one. Lengths must be finite, since a key holding NaN never equals itself and could never be found or evicted.
std::shared_ptr<const Layout> LayoutCache::find(std::string_view text, const Style& style) {
    if (!std::isfinite(style.size) || !std::isfinite(style.maxWidth) || !std::isfinite(style.maxHeight) || !std::isfinite(style.minScale) || !std::isfinite(style.lineSpacing)) {
        throw std::invalid_argument("Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.");
    }

    math::ColorCheck::check(style.color, "color", "a text style");
    math::ColorCheck::check(style.outlineColor, "outlineColor", "a text style");
    math::ColorCheck::check(style.shadowColor, "shadowColor", "a text style");

    const auto found = index.find(makeKey(text, style));
    if (found == index.end()) {
        return nullptr;
    }

    entries.splice(entries.begin(), entries, found->second);
    return found->second->layout;
}

std::shared_ptr<const Layout> LayoutCache::layout(std::string_view text, const Style& style) {
    if (std::shared_ptr<const Layout> cached = find(text, style)) {
        return cached;
    }

    if (!next) {
        next = std::make_shared<Layout>();
        next->glyphs.reserve(kLayoutRoom);
        next->characters.reserve(kLayoutRoom);
    }

    Fit::layout(text, style, family, font, workspace, *next);
    return store(text, style);
}

// A layout that something outside the cache still holds keeps its lists, and the next text is laid out in a new layout instead.
std::shared_ptr<const Layout> LayoutCache::store(std::string_view text, const Style& style) {
    if (entries.size() < kCapacity) {
        Entry& entry = entries.emplace_front(std::string(text), style.language, makeKey(text, style), std::move(next));
        entry.text.reserve(kLayoutRoom);
        entry.key.text = entry.text;
        entry.key.language = entry.language;
        index.emplace(entry.key, entries.begin());
        return entry.layout;
    }

    auto slot = index.extract(entries.back().key);
    entries.splice(entries.begin(), entries, std::prev(entries.end()));
    Entry& entry = entries.front();
    entry.text.assign(text);
    entry.language.assign(style.language);
    entry.key = makeKey(entry.text, style);
    entry.key.language = entry.language;
    std::swap(entry.layout, next);
    if (next.use_count() > 1) {
        next.reset();
    }

    slot.key() = entry.key;
    slot.mapped() = entries.begin();
    index.insert(std::move(slot));
    return entry.layout;
}

void LayoutCache::clear() noexcept {
    index.clear();
    entries.clear();
}

void LayoutCache::dropWaitingForFonts() {
    for (auto entry = entries.begin(); entry != entries.end();) {
        if (!entry->layout->waitingForFonts) {
            ++entry;
            continue;
        }

        index.erase(entry->key);
        entry = entries.erase(entry);
    }
}

} // namespace haylen::text
