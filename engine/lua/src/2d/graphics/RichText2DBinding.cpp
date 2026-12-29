#include "2d/graphics/RichText2DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "2d/graphics/TextPath2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "text/FontBinding.hpp"

namespace haylen::lua::graphics2d {

const std::shared_ptr<haylen::text::RichTextRegistry>& RichText2DBinding::getRegistry(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::text::TextPlugin>().getRegistry();
}

haylen::text::RichTextOptions RichText2DBinding::readOptions(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> extraFields, std::vector<haylen::text::TextPlugin::FontName>* fontNames) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::text::TextPlugin& plugin = engine.getService<haylen::text::TextPlugin>();
    haylen::text::RichTextOptions options{.family = engine.getService<haylen::text::FontLibrary>().getDefaultFamily(), .images = [&engine](std::string_view path) { return engine.getAssets().load<haylen::graphics::Texture>("texture", path); }};

    // A retained text asks the font library for the names of its `[font]` tags that its options do not give, and the drawn texts of immediate draws get their lookup from the text plugin once they are made.
    if (fontNames == nullptr) {
        options.fonts = plugin.makeFontLookup({});
    }

    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kOptionFields, extraFields, [L, &plugin, &options, fontNames](std::string_view key) {
        if (key == "family") {
            options.family = lua::text::FontBinding::readFamily(L, lua_gettop(L));
        } else if (key == "size") {
            lua::Table::readValue(L, key, options.size);
        } else if (key == "bold") {
            lua::Table::readValue(L, key, options.bold);
        } else if (key == "italic") {
            lua::Table::readValue(L, key, options.italic);
        } else if (key == "color") {
            lua::Table::readValue(L, key, options.color);
        } else if (key == "maxWidth") {
            lua::Table::readValue(L, key, options.maxWidth);
        } else if (key == "align") {
            lua::Table::readValue(L, key, options.align);
        } else if (key == "direction") {
            lua::Table::readValue(L, key, options.direction);
        } else if (key == "tableDirection") {
            lua::Table::readValue(L, key, options.tableDirection);
        } else if (key == "language") {
            lua::Table::readValue(L, key, options.language);
        } else if (key == "lineSpacing") {
            lua::Table::readValue(L, key, options.lineSpacing);
        } else if (key == "lineHeight") {
            lua::Table::readValue(L, key, options.lineHeight);
        } else if (key == "scale") {
            lua::Table::readValue(L, key, options.scale);
        } else if (key == "revealSpeed") {
            lua::Table::readValue(L, key, options.revealSpeed);
        } else if (key == "underlineLinks") {
            lua::Table::readValue(L, key, options.underlineLinks);
        } else if (key == "balance") {
            lua::Table::readValue(L, key, options.balance);
        } else if (key == "ligatures") {
            lua::Table::readValue(L, key, options.ligatures);
        } else if (key == "code") {
            lua::Table::readValue(L, key, options.code);
        } else if (key == "pixelSnap") {
            lua::Table::readValue(L, key, options.pixelSnap);
        } else if (key == "fonts" && fontNames != nullptr) {
            readFonts(L, *fontNames);
        } else if (key == "fonts") {
            std::vector<haylen::text::TextPlugin::FontName> read;
            readFonts(L, read);
            options.fonts = plugin.makeFontLookup(read);
        }
    });
    // clang-format on
    return options;
}

// Reads the table on top of the stack, which maps font names to families, sorted by name, so the same fonts read the same every frame. The names are the keys of the table, which lives while the call reads them.
void RichText2DBinding::readFonts(lua_State* L, std::vector<haylen::text::TextPlugin::FontName>& fontNames) {
    lua::Table::requireType(L, "fonts", LUA_TTABLE);
    fontNames.clear();
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("The \"fonts\" option maps font names to families, so its keys must be strings.");
        }

        fontNames.emplace_back(lua::Stack::read<std::string_view>(L, -2), lua::text::FontBinding::readFamily(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    std::ranges::sort(fontNames, {}, &haylen::text::TextPlugin::FontName::first);
}

// Creates rich text with `newRichText(markup, {family, size, bold, italic, color, maxWidth, balance, align, direction, tableDirection, language, lineSpacing, lineHeight, scale, revealSpeed, underlineLinks, ligatures, code, pixelSnap, fonts})`.
int RichText2DBinding::newRichText(lua_State* L) {
    std::string markup = lua::Stack::read<std::string>(L, 1);
    lua::Stack::push(L, std::make_shared<haylen::text::RichText>(std::move(markup), readOptions(L, 2), getRegistry(L)));
    return 1;
}

int RichText2DBinding::escapeRichText(lua_State* L) {
    lua::Stack::push(L, haylen::text::RichText::escape(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

haylen::math::Color RichText2DBinding::readTint(lua_State* L, int index) {
    haylen::math::Color tint = haylen::math::Color::white();
    if (!lua_isnoneornil(L, index)) {
        lua::Table::readFields(L, index, kTintFields, {kOptionFields, lua::TypeConverter2D::kDrawOrderFields}, [L, &tint](std::string_view key) { lua::Table::readValue(L, key, tint); });
    }

    return tint;
}

// The fonts of the options go into storage every draw reuses, which lets go of their families once the draw found its text.
haylen::text::RichText& RichText2DBinding::getDrawnText(lua_State* L, int options) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::text::TextPlugin& plugin = engine.getService<haylen::text::TextPlugin>();
    std::vector<haylen::text::TextPlugin::FontName>& fonts = plugin.getDrawnFonts();
    fonts.clear();
    const haylen::text::RichTextOptions read = readOptions(L, options, {lua::TypeConverter2D::kDrawOrderFields, kTintFields}, &fonts);
    haylen::text::RichText& drawn = plugin.getDrawnText(lua::Stack::read<std::string_view>(L, 1), read, fonts, engine.getClock().getElapsed());
    fonts.clear();
    return drawn;
}

// Draws markup with `drawRichText(markup, x, y, options)`, where the options also take the tint and the draw order, and effects follow the time the app has run.
int RichText2DBinding::drawRichText(lua_State* L) {
    haylen::text::RichText& richText = getDrawnText(L, 4);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawRichText(richText, {lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}, {.order = lua::TypeConverter2D::readDrawOrder(L, 4, {kOptionFields, kTintFields}), .tint = readTint(L, 4)});
    return 0;
}

// Draws markup along a text path with `drawRichTextOnPath(markup, path, options)`, whose options are those of `drawRichText`.
int RichText2DBinding::drawRichTextOnPath(lua_State* L) {
    haylen::text::RichText& richText = getDrawnText(L, 3);
    const haylen::graphics2d::TextPath2D& path = lua::Userdata::check<haylen::graphics2d::TextPath2D>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawRichTextOnPath(richText, path, {.order = lua::TypeConverter2D::readDrawOrder(L, 3, {kOptionFields, kTintFields}), .tint = readTint(L, 3)});
    return 0;
}

int RichText2DBinding::measureRichText(lua_State* L) {
    const haylen::math::Vec2 size = getDrawnText(L, 2).getSize();
    lua::Stack::push(L, size.x);
    lua::Stack::push(L, size.y);
    return 2;
}

// Every buffer counts its glyphs from 1 like a Lua array, and `index` and `character` count from 1 too.
void RichText2DBinding::reserveRun(lua_State* L, ScriptedEffect& effect, std::size_t count) {
    if (count <= effect.capacity) {
        return;
    }

    effect.capacity = std::max(count, effect.capacity * 2);
    const std::array<std::pair<const char*, std::shared_ptr<haylen::core::FloatBuffer>*>, 12> channels{{{"index", &effect.index}, {"character", &effect.character}, {"codePoint", &effect.codePoint}, {"x", &effect.x}, {"y", &effect.y}, {"offsetX", &effect.offsetX}, {"offsetY", &effect.offsetY}, {"red", &effect.red}, {"green", &effect.green}, {"blue", &effect.blue}, {"alpha", &effect.alpha}, {"visible", &effect.visible}}};
    effect.run.push(L);
    for (const auto& [name, channel] : channels) {
        *channel = std::make_shared<haylen::core::FloatBuffer>(effect.capacity);
        lua::Userdata::emplace<haylen::core::FloatBuffer>(L, *channel);
        lua_setfield(L, -2, name);
    }

    lua_pop(L, 1);
}

void RichText2DBinding::writeRun(const ScriptedEffect& effect, const haylen::text::Effect::Run& run) {
    for (std::size_t slot = 0; slot < run.glyphs.size(); ++slot) {
        const haylen::text::Effect::Glyph& glyph = run.glyphs[slot];
        effect.index->getValues()[slot] = static_cast<float>(glyph.index + 1);
        effect.character->getValues()[slot] = static_cast<float>(glyph.character + 1);
        effect.codePoint->getValues()[slot] = static_cast<float>(glyph.codePoint);
        effect.x->getValues()[slot] = glyph.position.x;
        effect.y->getValues()[slot] = glyph.position.y;
        effect.offsetX->getValues()[slot] = glyph.offset.x;
        effect.offsetY->getValues()[slot] = glyph.offset.y;
        effect.red->getValues()[slot] = glyph.color.r;
        effect.green->getValues()[slot] = glyph.color.g;
        effect.blue->getValues()[slot] = glyph.color.b;
        effect.alpha->getValues()[slot] = glyph.color.a;
        effect.visible->getValues()[slot] = glyph.visible ? 1.0F : 0.0F;
    }
}

void RichText2DBinding::readRun(const ScriptedEffect& effect, const haylen::text::Effect::Run& run) {
    for (std::size_t slot = 0; slot < run.glyphs.size(); ++slot) {
        haylen::text::Effect::Glyph& glyph = run.glyphs[slot];
        glyph.offset = {effect.offsetX->getValues()[slot], effect.offsetY->getValues()[slot]};
        glyph.color = {effect.red->getValues()[slot], effect.green->getValues()[slot], effect.blue->getValues()[slot], effect.alpha->getValues()[slot]};
        glyph.visible = effect.visible->getValues()[slot] != 0.0F;
    }
}

// Clearing the keys of the tag before keeps the slots of the table, so tags with the same attributes refill it without growing it.
void RichText2DBinding::fillAttributes(lua_State* L, const haylen::text::Effect::Parameters& parameters) {
    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        lua_pop(L, 1);
        lua_pushvalue(L, -1);
        lua_pushnil(L);
        lua_rawset(L, table);
    }

    for (const auto& [key, value] : parameters.getValues()) {
        if (lua_stringtonumber(L, value.c_str()) == 0) {
            lua::Stack::push(L, value);
        }

        lua_setfield(L, table, key.c_str());
    }
}

// The function takes the run table and the attributes of the tag, and the glyphs read back the fields that the function may change.
void RichText2DBinding::runEffect(lua_State* main, ScriptedEffect& effect, const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters) {
    // clang-format off
    lua::Runtime::protectedRun(main, [&](lua_State* L) {
        if (!effect.function->push(L)) {
            return;
        }

        reserveRun(L, effect, run.glyphs.size());
        writeRun(effect, run);

        effect.run.push(L);
        lua_pushinteger(L, static_cast<lua_Integer>(run.glyphs.size()));
        lua_setfield(L, -2, "count");
        lua_pushnumber(L, run.time);
        lua_setfield(L, -2, "time");
        effect.attributes.push(L);
        fillAttributes(L, parameters);
        lua_call(L, 2, 0);

        readRun(effect, run);
    });
    // clang-format on
}

// Reads `{keys = {{time = 0, offsetX = 0, offsetY = 0, color = 'white', easing = 'linear'}, ...}, stagger = 0, loop = true}`.
haylen::text::KeyframeEffect RichText2DBinding::readKeyframes(lua_State* L, int index) {
    const lua::Options indexFields(L, index, {kKeyframeFields});
    haylen::text::KeyframeEffect::Options options;
    indexFields.read("stagger", options.stagger);
    indexFields.read("loop", options.loop);

    lua_getfield(L, index, "keys");
    lua::Table::requireType(L, "keys", LUA_TTABLE);
    const int keys = lua_gettop(L);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, keys));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, keys, item);
        lua::Table::requireItemType(L, "keys", item, LUA_TTABLE);
        const int key = lua_gettop(L);
        const lua::Options keyFields(L, key, {kKeyFields});
        haylen::text::KeyframeEffect::Key read;
        keyFields.read("time", read.time);
        keyFields.read("offsetX", read.offset.x);
        keyFields.read("offsetY", read.offset.y);
        keyFields.read("color", read.color);
        keyFields.read("easing", read.easing);
        options.keys.push_back(read);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return haylen::text::KeyframeEffect(std::move(options));
}

// Adds an effect with `addTextEffect(name, effect, {owner = owner})` and returns the connection that removes it. A function runs once for each `[name]` tag and frame over the glyphs of the tag, and a table of keys plays without Lua. The effect ends with its owner, or with the default owner.
int RichText2DBinding::addTextEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    if (lua_istable(L, 2)) {
        const lua::Owners::Listener owner = lua::Owners::readOwner(L, 3);
        haylen::text::KeyframeEffect keyframes = readKeyframes(L, 2);
        // clang-format off
        haylen::core::Connection connection = getRegistry(L)->addEffect(std::move(name), [keyframes = std::move(keyframes)](const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters) {
            keyframes.apply(run, parameters);
        });
        // clang-format on
        lua::Owners::pushConnection(L, owner, std::move(connection));
        return 1;
    }

    if (!lua_isfunction(L, 2)) {
        return luaL_typeerror(L, 2, "function or table");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    auto effect = std::make_shared<ScriptedEffect>();
    effect->function = listener.function;
    lua_newtable(L);
    effect->run = lua::Reference(L, -1);
    lua_newtable(L);
    effect->attributes = lua::Reference(L, -1);
    lua_pop(L, 2);

    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = getRegistry(L)->addEffect(std::move(name), [main, effect](const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters) {
        runEffect(main, *effect, run, parameters);
    });
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Adds an icon for `[icon=name]` with `addTextIcon(name, texture, {source, width, height, owner})`, and returns the connection that removes it.
int RichText2DBinding::addTextIcon(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    haylen::text::RichTextRegistry::Icon icon{.texture = lua::Stack::read<haylen::graphics::Texture>(L, 2)};
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kIconFields});
    if (fields) {
        fields->read("source", icon.source);
        fields->read("width", icon.size.x);
        fields->read("height", icon.size.y);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    haylen::core::Connection connection = getRegistry(L)->addIcon(std::move(name), std::move(icon), lifetime);
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int RichText2DBinding::textEffectNames(lua_State* L) {
    lua::Stack::push(L, getRegistry(L)->getEffectNames());
    return 1;
}

int RichText2DBinding::update(lua_State* L) {
    lua::Userdata::check<haylen::text::RichText>(L, 1).update(lua::Stack::read<float>(L, 2));
    return 0;
}

// Draws the text with `text:draw(x, y, options)`, where the options take the scale of the block from its top-left corner, the tint of every color and the draw order keys.
int RichText2DBinding::draw(lua_State* L) {
    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 4, {kDrawFields});
    haylen::math::Vec2 scale{1.0F, 1.0F};
    haylen::math::Color tint = haylen::math::Color::white();
    if (!lua_isnoneornil(L, 4)) {
        // clang-format off
        lua::Table::readFields(L, 4, kDrawFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &scale, &tint](std::string_view key) {
            if (key == "scale") {
                lua::Table::readValue(L, key, scale);
            } else {
                lua::Table::readValue(L, key, tint);
            }
        });
        // clang-format on
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawRichText(lua::Userdata::check<haylen::text::RichText>(L, 1), {lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}, {.order = order, .scale = scale, .tint = tint});
    return 0;
}

// Returns the size of the block, or with `text:size(maxWidth)` the size the block takes at another wrap width without changing the text, which is how a container measures text before placing it.
int RichText2DBinding::size(lua_State* L) {
    haylen::text::RichText& richText = lua::Userdata::check<haylen::text::RichText>(L, 1);
    const haylen::math::Vec2 measured = lua_isnoneornil(L, 2) ? richText.getSize() : richText.getLayout(lua::Stack::read<float>(L, 2)).size;
    lua::Stack::push(L, measured.x);
    lua::Stack::push(L, measured.y);
    return 2;
}

int RichText2DBinding::linkAt(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getLinkAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

int RichText2DBinding::hintAt(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getHintAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

// A negative count shows every character.
int RichText2DBinding::setVisibleCharacters(lua_State* L) {
    haylen::text::RichText& richText = lua::Userdata::check<haylen::text::RichText>(L, 1);
    const lua_Integer count = luaL_checkinteger(L, 3);
    richText.setVisibleCharacters(count < 0 ? richText.getCharacterCount() : static_cast<std::size_t>(count));
    return 0;
}

// Returns the layout of this moment as `{size, lineCount, glyphs, boxes, images, links, hints, characters, lines}`, the way the text draws now.
int RichText2DBinding::frame(lua_State* L) {
    haylen::text::RichText& richText = lua::Userdata::check<haylen::text::RichText>(L, 1);
    const haylen::text::Layout& frame = richText.getFrame();
    lua_createtable(L, 0, 9);
    lua::Stack::push(L, frame.size);
    lua_setfield(L, -2, "size");
    lua::Stack::push(L, frame.lineCount);
    lua_setfield(L, -2, "lineCount");
    pushGlyphs(L, frame);
    lua_setfield(L, -2, "glyphs");
    pushBoxes(L, frame);
    lua_setfield(L, -2, "boxes");
    pushImages(L, frame);
    lua_setfield(L, -2, "images");
    pushAreas(L, frame.links, richText.getDocument().links, "link");
    lua_setfield(L, -2, "links");
    pushAreas(L, frame.hints, richText.getDocument().hints, "hint");
    lua_setfield(L, -2, "hints");
    pushCharacters(L, frame);
    lua_setfield(L, -2, "characters");
    pushLines(L, frame);
    lua_setfield(L, -2, "lines");
    return 1;
}

void RichText2DBinding::pushGlyphs(lua_State* L, const haylen::text::Layout& frame) {
    lua_createtable(L, static_cast<int>(frame.glyphs.size()), 0);
    for (std::size_t index = 0; index < frame.glyphs.size(); ++index) {
        const haylen::text::Layout::Glyph& glyph = frame.glyphs[index];
        const haylen::text::Layout::Look& look = frame.looks[glyph.look];
        std::string character;
        haylen::core::Utf8::append(character, glyph.codePoint);
        lua_createtable(L, 0, 12);
        lua::Stack::push(L, character);
        lua_setfield(L, -2, "char");
        lua::Stack::push(L, glyph.index);
        lua_setfield(L, -2, "index");
        lua::Stack::push(L, glyph.character + 1);
        lua_setfield(L, -2, "character");
        lua::Stack::push(L, haylen::math::Rect2D{glyph.position.x, glyph.position.y, glyph.size.x, glyph.size.y});
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, glyph.baseline);
        lua_setfield(L, -2, "baseline");
        lua::Stack::push(L, glyph.color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, glyph.visible);
        lua_setfield(L, -2, "visible");
        lua::Stack::push(L, look.size);
        lua_setfield(L, -2, "size");
        lua::Stack::push(L, look.weight > 0.0F || look.emboldenOffset > 0.0F);
        lua_setfield(L, -2, "syntheticBold");
        lua::Stack::push(L, look.skew != 0.0F);
        lua_setfield(L, -2, "syntheticItalic");

        if (glyph.image.isValid()) {
            lua::Stack::push(L, glyph.image);
            lua_setfield(L, -2, "image");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void RichText2DBinding::pushBoxes(lua_State* L, const haylen::text::Layout& frame) {
    lua_createtable(L, static_cast<int>(frame.boxes.size()), 0);
    for (std::size_t index = 0; index < frame.boxes.size(); ++index) {
        const haylen::text::Layout::Box& box = frame.boxes[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, haylen::core::EnumNames<haylen::text::Layout::Box::Kind>::name(box.kind));
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, box.rect);
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, box.color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, box.visible);
        lua_setfield(L, -2, "visible");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void RichText2DBinding::pushImages(lua_State* L, const haylen::text::Layout& frame) {
    lua_createtable(L, static_cast<int>(frame.images.size()), 0);
    for (std::size_t index = 0; index < frame.images.size(); ++index) {
        const haylen::text::Layout::Image& image = frame.images[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, image.rect);
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, image.texture);
        lua_setfield(L, -2, "texture");
        lua::Stack::push(L, image.visible);
        lua_setfield(L, -2, "visible");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void RichText2DBinding::pushAreas(lua_State* L, const std::vector<haylen::text::Layout::Area>& areas, const std::vector<std::string>& values, const char* key) {
    lua_createtable(L, static_cast<int>(areas.size()), 0);
    for (std::size_t index = 0; index < areas.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, areas[index].rect);
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, values[areas[index].index]);
        lua_setfield(L, -2, key);
        lua::Stack::push(L, areas[index].visible);
        lua_setfield(L, -2, "visible");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Characters come in reading order with the code points of the text without markup they draw, counted from 1.
void RichText2DBinding::pushCharacters(lua_State* L, const haylen::text::Layout& frame) {
    lua_createtable(L, static_cast<int>(frame.characters.size()), 0);
    for (std::size_t index = 0; index < frame.characters.size(); ++index) {
        const haylen::text::Layout::Character& character = frame.characters[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, character.box);
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, character.begin + 1);
        lua_setfield(L, -2, "first");
        lua::Stack::push(L, character.end);
        lua_setfield(L, -2, "last");
        lua::Stack::push(L, character.rightToLeft);
        lua_setfield(L, -2, "rightToLeft");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void RichText2DBinding::pushLines(lua_State* L, const haylen::text::Layout& frame) {
    lua_createtable(L, static_cast<int>(frame.lines.size()), 0);
    for (std::size_t index = 0; index < frame.lines.size(); ++index) {
        const haylen::text::Layout::Line& line = frame.lines[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, line.box);
        lua_setfield(L, -2, "rect");
        lua::Stack::push(L, line.baseline);
        lua_setfield(L, -2, "baseline");
        lua::Stack::push(L, line.rightToLeft);
        lua_setfield(L, -2, "rightToLeft");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int RichText2DBinding::getMarkup(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getMarkup());
    return 1;
}

int RichText2DBinding::setMarkup(lua_State* L) {
    lua::Userdata::check<haylen::text::RichText>(L, 1).setMarkup(lua::Stack::read<std::string>(L, 3));
    return 0;
}

int RichText2DBinding::getMaxWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getOptions().maxWidth);
    return 1;
}

int RichText2DBinding::setMaxWidth(lua_State* L) {
    lua::Userdata::check<haylen::text::RichText>(L, 1).setMaxWidth(lua::Stack::read<float>(L, 3));
    return 0;
}

int RichText2DBinding::getScale(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getOptions().scale);
    return 1;
}

int RichText2DBinding::setScale(lua_State* L) {
    lua::Userdata::check<haylen::text::RichText>(L, 1).setScale(lua::Stack::read<float>(L, 3));
    return 0;
}

template <auto Option> int RichText2DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getOptions().*Option);
    return 1;
}

// An option set to another value lays the text out again and starts its reveal over, like any change of the options, and the value that it has already changes nothing.
template <auto Option> int RichText2DBinding::setOption(lua_State* L) {
    haylen::text::RichText& richText = lua::Userdata::check<haylen::text::RichText>(L, 1);
    haylen::text::RichTextOptions changed = richText.getOptions();
    changed.*Option = lua::Stack::read<std::remove_cvref_t<decltype(changed.*Option)>>(L, 3);
    if (changed.*Option != richText.getOptions().*Option) {
        richText.setOptions(std::move(changed));
    }
    return 0;
}

int RichText2DBinding::setFamily(lua_State* L) {
    haylen::text::RichText& richText = lua::Userdata::check<haylen::text::RichText>(L, 1);
    haylen::text::RichTextOptions changed = richText.getOptions();
    changed.family = lua::text::FontBinding::readFamily(L, 3);
    if (changed.family != richText.getOptions().family) {
        richText.setOptions(std::move(changed));
    }
    return 0;
}

int RichText2DBinding::getVisibleCharacters(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getVisibleCharacters());
    return 1;
}

int RichText2DBinding::getVisibleRatio(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getVisibleRatio());
    return 1;
}

int RichText2DBinding::setVisibleRatio(lua_State* L) {
    lua::Userdata::check<haylen::text::RichText>(L, 1).setVisibleRatio(lua::Stack::read<float>(L, 3));
    return 0;
}

int RichText2DBinding::characterCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getCharacterCount());
    return 1;
}

int RichText2DBinding::revealing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).isRevealing());
    return 1;
}

int RichText2DBinding::time(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RichText>(L, 1).getTime());
    return 1;
}

void RichText2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::text::RichText>(L).function("update", &lua::Binding::native<&update>).function("draw", &lua::Binding::native<&draw>).function("size", &lua::Binding::native<&size>).function("linkAt", &lua::Binding::native<&linkAt>).function("hintAt", &lua::Binding::native<&hintAt>).function("frame", &lua::Binding::native<&frame>).property("markup", &lua::Binding::native<&getMarkup>, &lua::Binding::native<&setMarkup>).property("maxWidth", &lua::Binding::native<&getMaxWidth>, &lua::Binding::native<&setMaxWidth>).property("scale", &lua::Binding::native<&getScale>, &lua::Binding::native<&setScale>).property("family", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::family>>, &lua::Binding::native<&setFamily>).property("bold", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::bold>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::bold>>).property("italic", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::italic>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::italic>>).property("color", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::color>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::color>>).property("align", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::align>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::align>>).property("direction", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::direction>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::direction>>).property("tableDirection", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::tableDirection>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::tableDirection>>).property("language", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::language>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::language>>).property("lineSpacing", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::lineSpacing>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::lineSpacing>>).property("lineHeight", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::lineHeight>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::lineHeight>>).property("revealSpeed", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::revealSpeed>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::revealSpeed>>).property("underlineLinks", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::underlineLinks>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::underlineLinks>>).property("ligatures", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::ligatures>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::ligatures>>).property("code", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::code>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::code>>).property("pixelSnap", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::pixelSnap>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::pixelSnap>>).property("balance", &lua::Binding::native<&getOption<&haylen::text::RichTextOptions::balance>>, &lua::Binding::native<&setOption<&haylen::text::RichTextOptions::balance>>).property("visibleCharacters", &lua::Binding::native<&getVisibleCharacters>, &lua::Binding::native<&setVisibleCharacters>).property("visibleRatio", &lua::Binding::native<&getVisibleRatio>, &lua::Binding::native<&setVisibleRatio>).property("characterCount", &lua::Binding::native<&characterCount>).property("revealing", &lua::Binding::native<&revealing>).property("time", &lua::Binding::native<&time>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::text::RichText>>).install();
}

} // namespace haylen::lua::graphics2d
