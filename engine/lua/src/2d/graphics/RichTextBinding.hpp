#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/Effect.hpp"
#include "haylen/text/KeyframeEffect.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::RichText> {
    static constexpr const char* kName = "haylen.RichText";
    using Storage = std::shared_ptr<haylen::text::RichText>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `RichText` class of `haylen.graphics2d`, and the functions that make, draw and measure rich text and add the effects and icons its markup names.
class RichTextBinding final {
  public:
    static void install(lua_State* L);

    static int newRichText(lua_State* L);
    static int drawRichText(lua_State* L);
    static int drawRichTextOnPath(lua_State* L);
    static int measureRichText(lua_State* L);
    static int addTextEffect(lua_State* L);
    static int addTextIcon(lua_State* L);
    static int textEffectNames(lua_State* L);

    // Reads the options of rich text, where a missing family takes the default font and `fonts` maps the names of `[font]` tags to families or fonts, which also land in `fontNames` in order of name when it is given.
    [[nodiscard]] static haylen::text::RichTextOptions readOptions(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> extraFields = {}, std::vector<haylen::text::TextPlugin::FontName>* fontNames = nullptr);
    [[nodiscard]] static const std::shared_ptr<haylen::text::RichTextRegistry>& getRegistry(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 18> kOptionFields{"family", "size", "bold", "italic", "color", "maxWidth", "balance", "align", "direction", "language", "lineSpacing", "lineHeight", "scale", "revealSpeed", "underlineLinks", "ligatures", "code", "fonts"};
    static constexpr std::array<std::string_view, 3> kIconFields{"source", "width", "height"};
    static constexpr std::array<std::string_view, 2> kDrawFields{"scale", "tint"};
    static constexpr std::array<std::string_view, 1> kTintFields{"tint"};

    // Returns the rich text that the text plugin keeps for the markup of an immediate draw or measure with the options at the index.
    [[nodiscard]] static haylen::text::RichText& getDrawnText(lua_State* L, int options);

    // Reads the tint of a rich text draw, which multiplies every color of the text.
    [[nodiscard]] static haylen::math::Color readTint(lua_State* L, int index);
    static void readFonts(lua_State* L, std::vector<haylen::text::TextPlugin::FontName>& fontNames);

    // The Lua side of an effect that a function scripts: the function, the run table that it receives with a float buffer for each field of the glyphs, and the table of the attributes of the tag. Every run reuses them, so a frame allocates nothing once the buffers fit the longest run.
    struct ScriptedEffect {
        std::shared_ptr<lua::Owners::Function> function;
        lua::Reference run;
        lua::Reference attributes;
        std::shared_ptr<haylen::core::FloatBuffer> index;
        std::shared_ptr<haylen::core::FloatBuffer> character;
        std::shared_ptr<haylen::core::FloatBuffer> codePoint;
        std::shared_ptr<haylen::core::FloatBuffer> x;
        std::shared_ptr<haylen::core::FloatBuffer> y;
        std::shared_ptr<haylen::core::FloatBuffer> offsetX;
        std::shared_ptr<haylen::core::FloatBuffer> offsetY;
        std::shared_ptr<haylen::core::FloatBuffer> red;
        std::shared_ptr<haylen::core::FloatBuffer> green;
        std::shared_ptr<haylen::core::FloatBuffer> blue;
        std::shared_ptr<haylen::core::FloatBuffer> alpha;
        std::shared_ptr<haylen::core::FloatBuffer> visible;
        std::size_t capacity = 0;
    };

    static constexpr std::array<std::string_view, 3> kKeyframeFields{"keys", "stagger", "loop"};
    static constexpr std::array<std::string_view, 5> kKeyFields{"time", "offsetX", "offsetY", "color", "easing"};

    // Runs a Lua effect once over the glyphs of a tag: the buffers of the run table take the glyphs, the function reads and writes them, and the glyphs read back their offset, color and visibility.
    static void runEffect(lua_State* main, ScriptedEffect& effect, const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters);

    // Makes the buffers of the run table hold at least `count` glyphs, growing them to twice their size or more.
    static void reserveRun(lua_State* L, ScriptedEffect& effect, std::size_t count);
    static void writeRun(const ScriptedEffect& effect, const haylen::text::Effect::Run& run);
    static void readRun(const ScriptedEffect& effect, const haylen::text::Effect::Run& run);

    // Fills the attributes table on top of the stack with the attributes of a tag, with numbers as numbers, after it forgot those of the tag before.
    static void fillAttributes(lua_State* L, const haylen::text::Effect::Parameters& parameters);

    // Reads the keys of an effect that the engine plays without Lua from the table at the index.
    [[nodiscard]] static haylen::text::KeyframeEffect readKeyframes(lua_State* L, int index);

    static void pushGlyphs(lua_State* L, const haylen::text::Layout& frame);
    static void pushBoxes(lua_State* L, const haylen::text::Layout& frame);
    static void pushImages(lua_State* L, const haylen::text::Layout& frame);
    static void pushAreas(lua_State* L, const std::vector<haylen::text::Layout::Area>& areas, const std::vector<std::string>& values, const char* key);
    static void pushCharacters(lua_State* L, const haylen::text::Layout& frame);
    static void pushLines(lua_State* L, const haylen::text::Layout& frame);

    static int update(lua_State* L);
    static int draw(lua_State* L);
    static int size(lua_State* L);
    static int linkAt(lua_State* L);
    static int hintAt(lua_State* L);
    static int setVisibleCharacters(lua_State* L);
    static int frame(lua_State* L);

    static int getMarkup(lua_State* L);
    static int setMarkup(lua_State* L);
    static int getMaxWidth(lua_State* L);
    static int setMaxWidth(lua_State* L);
    static int getScale(lua_State* L);
    static int setScale(lua_State* L);
    template <auto Option> static int getOption(lua_State* L);
    template <auto Option> static int setOption(lua_State* L);
    static int setFamily(lua_State* L);
    static int getVisibleCharacters(lua_State* L);
    static int getVisibleRatio(lua_State* L);
    static int setVisibleRatio(lua_State* L);
    static int characterCount(lua_State* L);
    static int revealing(lua_State* L);
    static int time(lua_State* L);
};

} // namespace haylen::lua::graphics2d
