#pragma once

#include <memory>
#include <utility>

#include "haylen/lua/Type.hpp"
#include "haylen/text/RuleHighlighter.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::RuleHighlighter> {
    static constexpr const char* kName = "haylen.RuleHighlighter";
    using Storage = std::shared_ptr<haylen::text::RuleHighlighter>;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `RuleHighlighter` class of `haylen.text`, which highlights the text of a buffer by the rules of its language and follows its edits.
class RuleHighlighterBinding final {
  public:
    static void install(lua_State* L);

    // Makes a highlighter with `newHighlighter(rules, buffer)`, where `rules` names built-in rules, such as `'lua'`, or is a table of rules.
    static int newHighlighter(lua_State* L);

  private:
    // The highlighter with the buffer it reads, which lives as long as the highlighter does.
    struct Holder {
        Holder(std::shared_ptr<haylen::text::Buffer> text, std::shared_ptr<const haylen::text::HighlightRules> rules) : buffer(std::move(text)), highlighter(std::move(rules), *buffer) {}

        std::shared_ptr<haylen::text::Buffer> buffer;
        haylen::text::RuleHighlighter highlighter;
    };

    static int name(lua_State* L);
    static int tokenNames(lua_State* L);
    static int done(lua_State* L);
    static int update(lua_State* L);
    static int tokens(lua_State* L);
    static int regionOpen(lua_State* L);
};

} // namespace haylen::lua::text
