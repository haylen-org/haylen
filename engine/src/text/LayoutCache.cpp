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

    ++lookups;
    const Key key = makeKey(text, style);
    const auto found = index.find(key);
    if (found == index.end()) {
        growFor(key);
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

// The layout of the text that comes stays however long it is, and the ones used longest ago leave until the others fit beside it.
std::shared_ptr<const Layout> LayoutCache::store(std::string_view text, const Style& style) {
    const std::size_t taken = next->glyphs.capacity();
    if (entries.size() < capacity) {
        add(text, style);
    } else {
        replaceOldest(text, style);
    }

    entries.front().glyphRoom = taken;
    glyphRoom += taken;
    while (glyphRoom > kMaxGlyphs && entries.size() > 1) {
        drop(std::prev(entries.end()));
    }

    return entries.front().layout;
}

void LayoutCache::add(std::string_view text, const Style& style) {
    Entry& entry = entries.emplace_front(std::string(text), style.language, makeKey(text, style), std::move(next));
    entry.text.reserve(kLayoutRoom);
    entry.key.text = entry.text;
    entry.key.language = entry.language;
    index.emplace(entry.key, entries.begin());
}

// A layout that something outside the cache still holds keeps its lists, and the next text is laid out in a new layout instead.
void LayoutCache::replaceOldest(std::string_view text, const Style& style) {
    noteDeparture(entries.back().key);
    auto slot = index.extract(entries.back().key);
    entries.splice(entries.begin(), entries, std::prev(entries.end()));
    Entry& entry = entries.front();
    glyphRoom -= entry.glyphRoom;
    entry.text.assign(text);
    entry.language.assign(style.language);
    entry.key = makeKey(entry.text, style);
    entry.key.language = entry.language;
    std::swap(entry.layout, next);
    if (next.use_count() > 1 || next->glyphs.capacity() > kMaxReusedGlyphs) {
        next.reset();
    }

    slot.key() = entry.key;
    slot.mapped() = entries.begin();
    index.insert(std::move(slot));
}

void LayoutCache::noteDeparture(const Key& key) {
    if (departed.empty()) {
        departed.resize(kDepartedSlots);
    }

    const std::size_t hash = KeyHash{}(key);
    departed[hash % kDepartedSlots] = {.hash = hash, .lookup = lookups};
}

void LayoutCache::growFor(const Key& key) noexcept {
    if (departed.empty() || capacity >= kMostCapacity) {
        return;
    }

    const std::size_t hash = KeyHash{}(key);
    const Departed& left = departed[hash % kDepartedSlots];
    if (left.hash == hash && left.lookup != 0 && lookups - left.lookup <= kSoon) {
        capacity *= 2;
        departed.assign(kDepartedSlots, {});
    }
}

void LayoutCache::drop(std::list<Entry>::iterator entry) {
    glyphRoom -= entry->glyphRoom;
    index.erase(entry->key);
    entries.erase(entry);
}

void LayoutCache::clear() noexcept {
    index.clear();
    entries.clear();
    glyphRoom = 0;
}

void LayoutCache::dropWaitingForFonts() {
    for (auto entry = entries.begin(); entry != entries.end();) {
        const auto current = entry++;
        if (current->layout->waitingForFonts) {
            drop(current);
        }
    }
}

} // namespace haylen::text
