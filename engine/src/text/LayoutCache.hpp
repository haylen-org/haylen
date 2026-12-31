#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "text/LayoutBuilder.hpp"

namespace haylen::text {

// Keeps the layouts of plain text a font or family made most recently, by text and by the fields of the style that change the layout, so labels and text drawn every frame shape once. Once the cache is full, a new layout takes the place of the one used longest ago with its key, its strings and, when nothing else holds that layout, its lists, and the cache keeps the storage the builder works in. Long texts count by their glyphs too, so a long text that changes in every frame keeps no more than `kMaxGlyphs`. A screen that shows more texts than the cache holds asks again for layouts that just left, which doubles the room for entries, so its texts shape once too. Every entry starts with room for a text of `kLayoutRoom` bytes, so a new text of that length, such as the text of a label or a cell, lays out in whichever entry it takes without allocating.
class LayoutCache final {
  public:
    // The most glyphs that the layouts have room for together, more than a screen of 4K full of small text shows.
    static constexpr std::size_t kMaxGlyphs = std::size_t{128} * 1024U;

    // A cache that lays text out with the family, or with the lone font when there is no family, and splits it by the language segmenters.
    LayoutCache(const FontFamily* textFamily, Font* textFont, std::shared_ptr<const LanguageSegmenters> segmenters);

    // Returns the layout of the text in the style, which the cache lays out when it does not hold it yet. A size, maximum width, maximum height, minimum scale or line spacing that is not finite throws `std::invalid_argument`.
    [[nodiscard]] std::shared_ptr<const Layout> layout(std::string_view text, const Style& style);

    // Drops the layouts that waited for a font of the system, so they are laid out again with the faces that arrived since.
    void dropWaitingForFonts();

    // Drops every layout, such as once a font they were laid out with changed.
    void clear() noexcept;

    // The glyphs that the layouts have room for together.
    [[nodiscard]] std::size_t getGlyphRoom() const noexcept {
        return glyphRoom;
    }

    // The most layouts that the cache keeps now.
    [[nodiscard]] std::size_t getCapacity() const noexcept {
        return capacity;
    }

  private:
    // The text and the language are views: a lookup views what it is given, and a cached key views the strings of its entry, which stays where the list built it.
    struct Key {
        std::string_view text;
        float size = 0.0F;
        float maxWidth = 0.0F;
        float maxHeight = 0.0F;
        float minScale = 0.0F;
        bool wrap = true;
        Balance balance = Balance::LastLine;
        float lineSpacing = 0.0F;
        LineHeight lineHeight = LineHeight::Natural;
        Alignment align = Alignment::Start;
        Direction direction = Direction::Auto;
        std::string_view language;
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        bool ligatures = true;
        bool code = false;

        friend bool operator==(const Key&, const Key&) = default;
    };

    struct KeyHash {
        [[nodiscard]] std::size_t operator()(const Key& key) const noexcept;
    };

    struct Entry {
        std::string text;
        std::string language;
        Key key;
        std::shared_ptr<Layout> layout;
        std::size_t glyphRoom = 0;
    };

    // A layout that left, by the hash of its key, and the count of the lookups then.
    struct Departed {
        std::size_t hash = 0;
        std::uint64_t lookup = 0;
    };

    static constexpr std::size_t kFirstCapacity = 512;
    static constexpr std::size_t kMostCapacity = 4096;

    // The slots of the layouts that left, each for the hashes that share it, and the lookups within which a layout that is asked for again left too early.
    static constexpr std::size_t kDepartedSlots = 4096;
    static constexpr std::uint64_t kSoon = 4 * kMostCapacity;

    static constexpr std::size_t kLayoutRoom = 32;

    // The most glyphs that a layout has room for that the next text takes over, so a short text never holds the room of a long one.
    static constexpr std::size_t kMaxReusedGlyphs = 1024;

    [[nodiscard]] static Key makeKey(std::string_view text, const Style& style) noexcept;

    [[nodiscard]] std::shared_ptr<const Layout> find(std::string_view text, const Style& style);
    [[nodiscard]] std::shared_ptr<const Layout> store(std::string_view text, const Style& style);
    void add(std::string_view text, const Style& style);
    void replaceOldest(std::string_view text, const Style& style);
    void drop(std::list<Entry>::iterator entry);

    // Remembers that the layout of a key leaves to make room, and doubles the capacity for a key whose layout left a moment ago.
    void noteDeparture(const Key& key);
    void growFor(const Key& key) noexcept;

    const FontFamily* family;
    Font* font;
    std::list<Entry> entries;
    std::size_t glyphRoom = 0;
    std::size_t capacity = kFirstCapacity;
    std::uint64_t lookups = 0;
    std::vector<Departed> departed;
    std::unordered_map<Key, std::list<Entry>::iterator, KeyHash> index;
    LayoutBuilder::Workspace workspace;

    // The layout the next text is laid out in: one that an entry gave up when a new layout took its place, or a new one.
    std::shared_ptr<Layout> next;
};

} // namespace haylen::text
