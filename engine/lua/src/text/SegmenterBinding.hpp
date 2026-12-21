#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Type.hpp"
#include "haylen/text/Segmenter.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::Segmenter> {
    static constexpr const char* kName = "haylen.Segmenter";
    using Storage = haylen::text::Segmenter;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Adds to `haylen.text` the functions that split text by the rules of Unicode: its grapheme clusters, the places where a line may break and the runs of its scripts, each at byte offsets of the UTF-8 text from 0.
class SegmenterBinding final {
  public:
    static void install(lua_State* L);

    static int graphemes(lua_State* L);
    static int lineBreaks(lua_State* L);
    static int scripts(lua_State* L);

  private:
    // The one segmenter of the Lua state in the registry, which keeps the storage of the libraries it runs between calls.
    static constexpr const char* kSegmenter = "haylen.segmenter";
    static constexpr std::array<std::string_view, 1> kLineBreakFields{"language"};

    // The code points of a text with the byte offset where each one starts, and the size of the text after the last one.
    struct Decoded {
        std::u32string codePoints;
        std::vector<std::size_t> offsets;
    };

    [[nodiscard]] static haylen::text::Segmenter& getSegmenter(lua_State* L);
    [[nodiscard]] static Decoded decode(std::string_view text);
};

} // namespace haylen::lua::text
