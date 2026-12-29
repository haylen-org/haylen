#include "2d/graphics/Graphics2DBinding.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/BlurMap2DBinding.hpp"
#include "2d/graphics/Box2DBinding.hpp"
#include "2d/graphics/BufferDraw2DBinding.hpp"
#include "2d/graphics/Camera2DBinding.hpp"
#include "2d/graphics/CameraRig2DBinding.hpp"
#include "2d/graphics/DistanceField2DBinding.hpp"
#include "2d/graphics/Glass2DBinding.hpp"
#include "2d/graphics/Group2DBinding.hpp"
#include "2d/graphics/Material2DBinding.hpp"
#include "2d/graphics/Mesh2DBinding.hpp"
#include "2d/graphics/NineSlice2DBinding.hpp"
#include "2d/graphics/Parallax2DBinding.hpp"
#include "2d/graphics/Path2DBinding.hpp"
#include "2d/graphics/PixelCanvas2DBinding.hpp"
#include "2d/graphics/Pointer2DBinding.hpp"
#include "2d/graphics/PolygonShape2DBinding.hpp"
#include "2d/graphics/RichText2DBinding.hpp"
#include "2d/graphics/Sprite2DBinding.hpp"
#include "2d/graphics/SpriteBatch2DBinding.hpp"
#include "2d/graphics/Stroke2DBinding.hpp"
#include "2d/graphics/TextPath2DBinding.hpp"
#include "2d/graphics/TileLayer2DBinding.hpp"
#include "2d/graphics/TileMapRenderer2DBinding.hpp"
#include "2d/lighting/Light2DBinding.hpp"
#include "2d/lighting/Occluder2DBinding.hpp"
#include "2d/nodes/Nodes2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "debug/PickRegistry.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/2d/graphics/Parallax2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "math/Polygon2DBinding.hpp"
#include "nodes/ComponentBinding.hpp"
#include "text/ColorRunReader.hpp"
#include "text/FontBinding.hpp"
#include "text/LayoutBinding.hpp"
#include "ui/SurfaceBinding.hpp"

namespace haylen::lua::graphics2d {

haylen::graphics2d::Renderer2D& Graphics2DBinding::getRenderer(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
}

haylen::text::Font& Graphics2DBinding::fontArgument(lua_State* L, int index) {
    return lua_isnoneornil(L, index) ? *lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getDefaultFont() : lua::Userdata::check<haylen::text::Font>(L, index);
}

haylen::graphics2d::Renderer2D::CanvasOptions Graphics2DBinding::readCanvasOptions(lua_State* L, int index) {
    haylen::graphics2d::Renderer2D::CanvasOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kCanvasFields, {}, [L, &options](std::string_view key) {
        if (key == "sort") {
            lua::Table::readValue(L, key, options.sort);
        } else if (key == "order") {
            lua::Table::readValue(L, key, options.order);
        } else if (key == "visibilityMask") {
            lua::Table::readValue(L, key, options.visibilityMask);
        } else if (key == "ambientLight") {
            lua::Table::readValue(L, key, options.ambientLight);
        } else if (key == "clear") {
            lua::Table::readValue(L, key, options.clear);
        } else if (key == "highDynamicRange") {
            lua::Table::readValue(L, key, options.highDynamicRange);
        } else if (key == "toneMapping") {
            lua::Table::readValue(L, key, options.toneMapping);
        } else if (key == "exposure") {
            lua::Table::readValue(L, key, options.exposure);
        } else if (key == "whitePoint") {
            lua::Table::readValue(L, key, options.whitePoint);
        } else if (key == "debugDrawings") {
            lua::Table::readValue(L, key, options.debugDrawings);
        } else {
            options.postProcess = readPostProcess(L, lua_gettop(L));
        }
    });
    // clang-format on
    return options;
}

haylen::graphics2d::PostProcess2D Graphics2DBinding::readPostProcess(lua_State* L, int post) {
    luaL_checktype(L, post, LUA_TTABLE);
    haylen::graphics2d::PostProcess2D process;
    // clang-format off
    lua::Table::readFields(L, post, kPostProcessFields, {}, [L, &process](std::string_view key) {
        if (key == "tint") {
            lua::Table::readValue(L, key, process.tint);
        } else if (key == "saturation") {
            lua::Table::readValue(L, key, process.saturation);
        } else if (key == "brightness") {
            lua::Table::readValue(L, key, process.brightness);
        } else if (key == "contrast") {
            lua::Table::readValue(L, key, process.contrast);
        } else if (key == "vignetteStrength") {
            lua::Table::readValue(L, key, process.vignetteStrength);
        } else if (key == "vignetteRadius") {
            lua::Table::readValue(L, key, process.vignetteRadius);
        } else if (key == "vignetteSoftness") {
            lua::Table::readValue(L, key, process.vignetteSoftness);
        } else if (key == "distortion") {
            lua::Table::readValue(L, key, process.distortion);
        } else if (key == "chromaticAberration") {
            lua::Table::readValue(L, key, process.chromaticAberration);
        } else if (key == "pixelate") {
            lua::Table::readValue(L, key, process.pixelate);
        } else if (key == "blur") {
            BlurMap2DBinding::read(L, key, process.blur, process.blurMap);
        } else if (key == "bloomStrength") {
            lua::Table::readValue(L, key, process.bloomStrength);
        } else if (key == "bloomThreshold") {
            lua::Table::readValue(L, key, process.bloomThreshold);
        } else if (key == "bloomRadius") {
            lua::Table::readValue(L, key, process.bloomRadius);
        } else if (key == "colorLutStrength") {
            lua::Table::readValue(L, key, process.colorLutStrength);
        } else if (key == "grain") {
            lua::Table::readValue(L, key, process.grain);
        } else if (key == "fade") {
            lua::Table::readValue(L, key, process.fade);
        } else if (key == "colorLut") {
            lua::Table::readValue(L, key, process.colorLut);
        } else if (key == "colorVision") {
            process.colorVision = readColorVision(L);
        } else if (key == "correctColorVision") {
            lua::Table::readValue(L, key, process.correctColorVision);
        } else if (key == "dither") {
            lua::Table::readValue(L, key, process.dither);
        } else {
            lua::Table::readValue(L, key, process.materials);
        }
    });
    // clang-format on
    return process;
}

haylen::graphics::ColorVision::Kind Graphics2DBinding::readColorVision(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, -1);
    const std::optional<haylen::graphics::ColorVision::Kind> found = haylen::core::EnumNames<haylen::graphics::ColorVision::Kind>::fromName(name);
    if (!found) {
        throw std::runtime_error(std::format("The color vision \"{}\" is unknown. It is \"normal\", \"protanopia\", \"deuteranopia\" or \"tritanopia\".", name));
    }

    return *found;
}

void Graphics2DBinding::assignFields(lua_State* L, int options) {
    if (lua_isnoneornil(L, options)) {
        return;
    }

    luaL_checktype(L, options, LUA_TTABLE);
    const int object = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, options) != 0) {
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_settable(L, object);
    }
}

// Creates a sprite with `newSprite(texture, {x = 10, y = 20, layer = 2, ...})`.
int Graphics2DBinding::newSprite(lua_State* L) {
    haylen::graphics2d::Sprite2D sprite;
    sprite.texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);

    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
    }

    lua_settop(L, 2);
    lua::Userdata::emplace<haylen::graphics2d::Sprite2D>(L, std::move(sprite));
    assignFields(L, 2);
    return 1;
}

// Creates a parallax layer with `newParallax(texture, {scrollScale = {0.5, 0.5}, repeatX = true, autoscroll = {-20, 0}, ...})`.
int Graphics2DBinding::newParallax(lua_State* L) {
    haylen::graphics2d::Parallax2D parallax;
    parallax.texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);

    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
    }

    lua_settop(L, 2);
    lua::Userdata::emplace<haylen::graphics2d::Parallax2D>(L, std::move(parallax));
    assignFields(L, 2);
    return 1;
}

int Graphics2DBinding::blendCameras(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics2d::Camera2D>(L, haylen::graphics2d::Camera2D::blend(lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1), lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

// Makes a batch of one texture with `newSpriteBatch(texture)`, or of several with `newSpriteBatch({texture, ...})`.
int Graphics2DBinding::newSpriteBatch(lua_State* L) {
    SpriteBatch2DBinding::Textures textures;
    const std::span<const haylen::graphics::Texture> read = SpriteBatch2DBinding::readTextures(L, 1, textures);
    lua::Userdata::emplace<haylen::graphics2d::SpriteBatch2D>(L, std::make_shared<haylen::graphics2d::SpriteBatch2D>(std::vector<haylen::graphics::Texture>(read.begin(), read.end())));
    return 1;
}

int Graphics2DBinding::newCamera(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics2d::Camera2D>(L);
    return 1;
}

// Builds a nine-slice with `newNineSlice(texture, {source = rect, borders = {left, top, right, bottom}, fill})` or `newNineSlice(texture, {pieces = {nine rects}, fill})`.
int Graphics2DBinding::newNineSlice(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kNineSliceFields});

    haylen::graphics2d::NineSlice2D slice;
    lua_getfield(L, 2, "pieces");
    if (!lua_isnil(L, -1)) {
        const std::vector<haylen::math::Rect2D> pieces = lua::Stack::read<std::vector<haylen::math::Rect2D>>(L, -1);
        luaL_argcheck(L, pieces.size() == 9, 2, "a nine-slice needs exactly nine pieces");
        std::array<haylen::math::Rect2D, 9> regions{};
        std::copy(pieces.begin(), pieces.end(), regions.begin());
        slice = haylen::graphics2d::NineSlice2D::fromPieces(texture, regions);
    } else {
        haylen::math::Rect2D source{};
        std::array<float, 4> borders{};
        fields.read("source", source);
        lua_getfield(L, 2, "borders");
        const std::vector<float> values = lua::Stack::read<std::vector<float>>(L, -1);
        luaL_argcheck(L, values.size() == 4, 2, "borders need left, top, right and bottom");
        std::copy(values.begin(), values.end(), borders.begin());
        lua_pop(L, 1);
        slice = haylen::graphics2d::NineSlice2D::fromBorders(texture, source, {borders[0], borders[1], borders[2], borders[3]});
    }

    lua_pop(L, 1);

    fields.read("fill", slice.fill);
    lua::Userdata::emplace<haylen::graphics2d::NineSlice2D>(L, std::move(slice));
    return 1;
}

// The value of `pick` is read only while the inspector picks, so the draws of a shipped app never look for it.
int Graphics2DBinding::pushPick(lua_State* L, int options) {
    if (lua_type(L, options) != LUA_TTABLE || !getRenderer(L).isPicking()) {
        return 0;
    }

    const int type = lua_getfield(L, options, "pick");
    if (type == LUA_TNIL) {
        lua_pop(L, 1);
        return 0;
    }

    if (type != LUA_TTABLE && type != LUA_TUSERDATA) {
        lua_pop(L, 1);
        throw std::invalid_argument("The option \"pick\" takes the table or the userdata that the inspector selects when a press on the screen picks the draw.");
    }

    return lua_gettop(L);
}

// The value names the draw by its address while it lives, and the inspector edits its fields, such as `x` and `y`, the way it edits a sprite.
void Graphics2DBinding::offerPick(lua_State* L, int value, const haylen::debug::Picking::Placement& placement, int layer) {
    haylen::graphics2d::Renderer2D& renderer = getRenderer(L);
    const std::uint64_t owner = haylen::debug::Picking::ownerOf(lua_topointer(L, value));
    if (renderer.isPickSearching()) {
        lua::debug::PickRegistry::remember(L, value, owner, nullptr);
    }

    renderer.offerPick({.owner = owner}, placement, layer);
    lua_remove(L, value);
}

haylen::debug::Picking::Placement Graphics2DBinding::placeRect(const haylen::math::Rect2D& rect, float rotation) {
    const haylen::math::Vec2 center = rect.getCenter();
    const haylen::math::Vec2 half{rect.width * 0.5F, rect.height * 0.5F};
    const haylen::math::Transform2D placed = haylen::math::Transform2D::compose(center, rotation, {1.0F, 1.0F});
    haylen::debug::Picking::Placement placement{.position = rect.getMin(), .rotation = rotation};
    placement.outline = {placed.apply({-half.x, -half.y}), placed.apply({half.x, -half.y}), placed.apply({half.x, half.y}), placed.apply({-half.x, half.y})};
    return placement;
}

// Adds a drawer with `addDebugDrawer(name, function(kind) ... end[, {owner = owner}])`, which draws into every canvas while the debug drawing is on, and receives the kind of the canvas. The views of 3D take the drawers of `graphics3d.addDebugDrawer`.
int Graphics2DBinding::addDebugDrawer(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_argcheck(L, !name.empty(), 1, "a drawing needs a name");
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().addDrawer(std::move(name), [function = listener.function, main](const haylen::debug::DebugDrawClient& target) {
        const haylen::debug::DrawingDestination destination = target.getDestination();
        if (destination != haylen::debug::DrawingDestination::View && function->push(main)) {
            lua::Stack::push(main, haylen::core::EnumNames<haylen::debug::DrawingDestination>::name(destination));
            lua::Runtime::protectedCall(main, 1, 0);
        }
    });
    // clang-format on

    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Draws over every canvas just before it closes with `addCanvasOverlay(fn, {owner})`, where `fn(kind)` draws in the coordinates of the canvas, whose kind is `'world'`, `'screen'` or `'target'`.
int Graphics2DBinding::addCanvasOverlay(lua_State* L) {
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 1, 2);
    haylen::graphics2d::Renderer2D& renderer = getRenderer(L);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Connection connection = renderer.addCanvasOverlay([function = listener.function, main](haylen::graphics2d::Renderer2D& drawing) { runOverlay(*function, main, drawing); }, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

void Graphics2DBinding::runOverlay(const lua::Owners::Function& function, lua_State* L, haylen::graphics2d::Renderer2D& renderer) {
    if (!function.push(L)) {
        return;
    }

    lua::Stack::push(L, renderer.getCanvasKind());
    lua::Runtime::protectedCall(L, 1, 0);
}

int Graphics2DBinding::beginWorld(lua_State* L) {
    getRenderer(L).beginWorld(lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1), readCanvasOptions(L, 2));
    return 0;
}

int Graphics2DBinding::beginScreen(lua_State* L) {
    getRenderer(L).beginScreen(readCanvasOptions(L, 1));
    return 0;
}

int Graphics2DBinding::beginTarget(lua_State* L) {
    getRenderer(L).beginTarget(lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1), lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 2), readCanvasOptions(L, 3));
    return 0;
}

// Draws a texture immediately with `draw(texture, x, y, {source, width, height, scaleX, scaleY, pivotX, pivotY, rotation, tilt, color, flash, flipHorizontal, flipVertical, flipDiagonal, partColors, effect, pick})`, which takes the options of the order of a draw too, such as `layer` and `blend`.
int Graphics2DBinding::draw(lua_State* L) {
    haylen::graphics2d::Sprite2D sprite;
    sprite.texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);
    sprite.position = {lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    if (!lua_isnoneornil(L, 4)) {
        const haylen::graphics2d::SpriteInstance2D instance = lua::TypeConverter2D::readSpriteInstance(L, 4, sprite.texture, {.position = sprite.position}, {kDrawFields, lua::TypeConverter2D::kDrawOrderFields, kPickFields});
        sprite.position = instance.position;
        sprite.source = instance.source;
        sprite.size = instance.size;
        sprite.pivot = instance.pivot;
        sprite.rotation = instance.rotation;
        sprite.tilt = instance.tilt;
        sprite.color = instance.color;
        sprite.flash = instance.flash;
        sprite.flip = instance.flip;
        // clang-format off
        lua::Table::readFields(L, 4, kDrawFields, {lua::TypeConverter2D::kSpriteInstanceFields, lua::TypeConverter2D::kDrawOrderFields, kPickFields}, [L, &sprite](std::string_view key) {
            if (key == "scaleX") {
                lua::Table::readValue(L, key, sprite.scale.x);
            } else if (key == "scaleY") {
                lua::Table::readValue(L, key, sprite.scale.y);
            } else if (key == "partColors") {
                lua::Table::readValue(L, key, sprite.partColors);
            } else if (key == "effect") {
                lua::Table::readValue(L, key, sprite.effect);
            }
        });
        // clang-format on
        sprite.order = lua::TypeConverter2D::readDrawOrder(L, 4, {lua::TypeConverter2D::kSpriteInstanceFields, kDrawFields, kPickFields});
    }

    getRenderer(L).draw(sprite);
    if (const int pick = pushPick(L, 4); pick != 0) {
        const haylen::math::Vec2 natural = sprite.source.isEmpty() ? sprite.texture.getSize() : sprite.source.getSize();
        offerPick(L, pick, Sprite2DBinding::place(sprite, natural), sprite.order.layer);
    }

    return 0;
}

// Draws a vector image with `drawVector(image, x, y[, options])`, at the size of the image unless the options give one, where the options take the keys of `draw` but `source` and `partColors`.
int Graphics2DBinding::drawVector(lua_State* L) {
    const haylen::graphics::VectorImage& image = lua::Userdata::check<haylen::graphics::VectorImage>(L, 1);
    haylen::graphics2d::Sprite2D sprite;
    sprite.position = {lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 4, kVectorFields, {lua::TypeConverter2D::kDrawOrderFields, kPickFields}, [L, &sprite](std::string_view key) {
            if (key == "x") {
                lua::Table::readValue(L, key, sprite.position.x);
            } else if (key == "y") {
                lua::Table::readValue(L, key, sprite.position.y);
            } else if (key == "width") {
                lua::Table::readValue(L, key, sprite.size.x);
            } else if (key == "height") {
                lua::Table::readValue(L, key, sprite.size.y);
            } else if (key == "scaleX") {
                lua::Table::readValue(L, key, sprite.scale.x);
            } else if (key == "scaleY") {
                lua::Table::readValue(L, key, sprite.scale.y);
            } else if (key == "pivotX") {
                lua::Table::readValue(L, key, sprite.pivot.x);
            } else if (key == "pivotY") {
                lua::Table::readValue(L, key, sprite.pivot.y);
            } else if (key == "rotation") {
                lua::Table::readValue(L, key, sprite.rotation);
            } else if (key == "tilt") {
                lua::Table::readValue(L, key, sprite.tilt);
            } else if (key == "color") {
                lua::Table::readValue(L, key, sprite.color);
            } else if (key == "flash") {
                lua::Table::readValue(L, key, sprite.flash);
            } else if (key == "flipHorizontal") {
                lua::Table::readValue(L, key, sprite.flip.horizontal);
            } else if (key == "flipVertical") {
                lua::Table::readValue(L, key, sprite.flip.vertical);
            } else if (key == "flipDiagonal") {
                lua::Table::readValue(L, key, sprite.flip.diagonal);
            }
        });
        // clang-format on
        sprite.order = lua::TypeConverter2D::readDrawOrder(L, 4, {kVectorFields, kPickFields});
    }

    getRenderer(L).drawVector(image, sprite);
    if (const int pick = pushPick(L, 4); pick != 0) {
        offerPick(L, pick, Sprite2DBinding::place(sprite, image.getSize()), sprite.order.layer);
    }

    return 0;
}

// Draws a list of sprite tables of one texture, or of a list of textures that each sprite picks from with its `texture`, as a single batch with `drawBatch(textures, {{x, y, width, height, ...}, ...}, order)`, or the sprites a float buffer holds with `drawBatch(textures, buffer, {fields = {'x', 'y', ...}, width = ..., ...}, order)`, where the table is the template of every sprite.
int Graphics2DBinding::drawBatch(lua_State* L) {
    SpriteBatch2DBinding::Textures held;
    const std::span<const haylen::graphics::Texture> textures = SpriteBatch2DBinding::readTextures(L, 1, held);
    haylen::graphics2d::SpriteBatch2D::checkTextures(textures);

    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        return drawBufferBatch(L, textures, *buffer);
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<haylen::graphics2d::SpriteInstance2D>& sprites = batchSprites;
    std::vector<haylen::graphics2d::PartColors2D>& partColors = batchPartColors;
    std::vector<haylen::graphics2d::SpriteData2D>& data = batchData;
    sprites.resize(static_cast<std::size_t>(lua_rawlen(L, 2)));
    partColors.clear();
    data.clear();
    for (std::size_t index = 0; index < sprites.size(); ++index) {
        lua_rawgeti(L, 2, static_cast<lua_Integer>(index + 1));
        lua::Table::requireItemType(L, "sprites", static_cast<lua_Integer>(index + 1), LUA_TTABLE);
        const std::optional<haylen::graphics2d::SpriteData2D> spriteData = SpriteBatch2DBinding::readSpriteData(L, -1, textures.size());
        if (spriteData) {
            data.resize(sprites.size());
            data[index] = *spriteData;
        }

        sprites[index] = lua::TypeConverter2D::readSpriteInstance(L, -1, textures[spriteData ? spriteData->texture : 0], {}, {SpriteBatch2DBinding::kPartColorFields, SpriteBatch2DBinding::kDataFields});
        if (lua_getfield(L, -1, "partColors") != LUA_TNIL) {
            partColors.resize(sprites.size());
            partColors[index] = lua::Stack::read<haylen::graphics2d::PartColors2D>(L, -1);
        }

        lua_pop(L, 2);
    }

    getRenderer(L).drawBatch(textures, sprites, data, {.order = lua::TypeConverter2D::readDrawOrder(L, 3), .partColors = partColors});
    return 0;
}

// The table at 3 is the template of every sprite, with the fields the buffer holds for each sprite.
int Graphics2DBinding::drawBufferBatch(lua_State* L, std::span<const haylen::graphics::Texture> textures, const haylen::core::FloatBuffer& buffer) {
    luaL_checktype(L, 3, LUA_TTABLE);
    const haylen::graphics2d::SpriteData2D data = SpriteBatch2DBinding::readSpriteData(L, 3, textures.size()).value_or(haylen::graphics2d::SpriteData2D{});
    const haylen::graphics2d::SpriteInstance2D sprite = lua::TypeConverter2D::readSpriteInstance(L, 3, textures[data.texture], {}, {SpriteBatch2DBinding::kLayoutFields, SpriteBatch2DBinding::kDataFields});
    if (lua_getfield(L, 3, "fields") != LUA_TTABLE) {
        throw std::runtime_error("A \"drawBatch\" call with a float buffer needs the fields each sprite takes, such as \"fields = {'x', 'y'}\".");
    }

    const haylen::graphics2d::SpriteLayout2D layout = SpriteBatch2DBinding::readLayout(L, -1, sprite, data);
    lua_pop(L, 1);
    getRenderer(L).drawBatch(textures, buffer.getValues(), layout, lua::TypeConverter2D::readDrawOrder(L, 4));
    return 0;
}

// Draws a baked batch with `drawStatic(batch[, x, y[, order]])`, where `x` and `y` shift the whole batch without rebaking it.
int Graphics2DBinding::drawStatic(lua_State* L) {
    const haylen::math::Vec2 offset{lua::Converter<float>::readOr(L, 2, 0.0), lua::Converter<float>::readOr(L, 3, 0.0)};
    getRenderer(L).drawStatic(lua::Userdata::check<haylen::graphics2d::StaticSpriteBatch2D>(L, 1), {.order = lua::TypeConverter2D::readDrawOrder(L, 4), .offset = offset});
    return 0;
}

int Graphics2DBinding::drawRect(lua_State* L) {
    const haylen::math::Rect2D rect = lua::Stack::read<haylen::math::Rect2D>(L, 1);
    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 3, {kPickFields});
    getRenderer(L).drawRect(rect, lua::Stack::read<haylen::math::Color>(L, 2), order);
    if (const int pick = pushPick(L, 3); pick != 0) {
        offerPick(L, pick, placeRect(rect, 0.0F), order.layer);
    }

    return 0;
}

int Graphics2DBinding::drawRectOutline(lua_State* L) {
    getRenderer(L).drawRectOutline(lua::Stack::read<haylen::math::Rect2D>(L, 1), lua::Stack::read<float>(L, 2), lua::Stack::read<haylen::math::Color>(L, 3), lua::TypeConverter2D::readDrawOrder(L, 4));
    return 0;
}

int Graphics2DBinding::drawLine(lua_State* L) {
    getRenderer(L).drawLine({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)}, {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, lua::Stack::read<float>(L, 5), lua::Stack::read<haylen::math::Color>(L, 6), lua::TypeConverter2D::readDrawOrder(L, 7));
    return 0;
}

int Graphics2DBinding::drawCircle(lua_State* L) {
    getRenderer(L).drawCircle({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)}, lua::Stack::read<float>(L, 3), lua::Stack::read<haylen::math::Color>(L, 4), lua::TypeConverter2D::readDrawOrder(L, 5));
    return 0;
}

int Graphics2DBinding::drawEllipse(lua_State* L) {
    getRenderer(L).drawEllipse({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)}, {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, lua::Stack::read<haylen::math::Color>(L, 5), lua::TypeConverter2D::readDrawOrder(L, 6));
    return 0;
}

// Draws with `drawPoints(points, {radius, color, colors, count, layer, ...})`, whose points come from a flat list of numbers or a float buffer.
int Graphics2DBinding::drawPoints(lua_State* L) {
    Stroke2DBinding::readPoints(L, 1, pointScratch);
    float radius = 1.0F;
    std::optional<std::size_t> count;
    std::optional<haylen::math::Color> color;
    bool eachColor = false;
    colorScratch.clear();
    haylen::graphics2d::DrawOrder2D order;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        order = lua::TypeConverter2D::readDrawOrder(L, 2, {kPointFields});
        // clang-format off
        lua::Table::readFields(L, 2, kPointFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &radius, &count, &color, &eachColor](std::string_view key) {
            if (key == "radius") {
                lua::Table::readValue(L, key, radius);
            } else if (key == "color") {
                lua::Table::readValue(L, key, color.emplace());
            } else if (key == "colors") {
                lua::Table::readValue(L, key, colorScratch);
                eachColor = true;
            } else {
                lua::Table::readValue(L, key, count.emplace());
            }
        });
        // clang-format on
    }

    if (color && eachColor) {
        throw std::invalid_argument("Points take either one \"color\" or \"colors\" for each point.");
    }

    if (eachColor && colorScratch.size() != pointScratch.size()) {
        throw std::invalid_argument(std::format("Points take one color for each of their {} points.", pointScratch.size()));
    }

    if (!eachColor) {
        colorScratch.push_back(color.value_or(haylen::math::Color::white()));
    }

    const std::size_t drawn = count.value_or(pointScratch.size());
    if (drawn > pointScratch.size()) {
        throw std::invalid_argument(std::format("The points draw {} of the {} they were given.", drawn, pointScratch.size()));
    }

    const std::span<const haylen::math::Color> used = eachColor ? std::span<const haylen::math::Color>(colorScratch).first(drawn) : std::span<const haylen::math::Color>(colorScratch);
    getRenderer(L).drawPoints(std::span(pointScratch).first(drawn), radius, used, order);
    return 0;
}

int Graphics2DBinding::drawRing(lua_State* L) {
    getRenderer(L).drawRing({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)}, lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<haylen::math::Color>(L, 5), lua::TypeConverter2D::readDrawOrder(L, 6));
    return 0;
}

int Graphics2DBinding::drawArc(lua_State* L) {
    getRenderer(L).drawArc({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)}, lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<float>(L, 5), lua::Stack::read<float>(L, 6), lua::Stack::read<haylen::math::Color>(L, 7), lua::TypeConverter2D::readDrawOrder(L, 8));
    return 0;
}

// Draws a rounded rectangle, an ellipse, a circle, a capsule, a ring or an arc with `drawShape(rect, {kind, polygon, radius, rotation, startAngle, sweep, color, texture, source, borderWidth, borderColor, softness, layer, depth, ...})`.
int Graphics2DBinding::drawShape(lua_State* L) {
    haylen::graphics2d::Shape2D shape{.bounds = lua::Stack::read<haylen::math::Rect2D>(L, 1)};
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 2, lua::TypeConverter2D::kShapeFields, {lua::TypeConverter2D::kDrawOrderFields, kPickFields}, [L, &shape](std::string_view key) {
            lua::TypeConverter2D::readShapeField(L, key, shape);
        });
        // clang-format on
    }

    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 2, {lua::TypeConverter2D::kShapeFields, kPickFields});
    getRenderer(L).drawShape(shape, order);
    if (const int pick = pushPick(L, 2); pick != 0) {
        offerPick(L, pick, placeRect(shape.bounds, shape.rotation), order.layer);
    }

    return 0;
}

// Fills a polygon or a shape of outlines with `drawPolygon(points or shape, color, order)`, where a shape takes the outlines of `m.polygon`.
int Graphics2DBinding::drawPolygon(lua_State* L) {
    lua::math::Polygon2DBinding::readShape(L, 1, pointScratch, countScratch);
    getRenderer(L).drawPolygon(pointScratch, countScratch, lua::Stack::read<haylen::math::Color>(L, 2), lua::TypeConverter2D::readDrawOrder(L, 3));
    return 0;
}

int Graphics2DBinding::drawPolyline(lua_State* L) {
    lua::Stack::readInto(L, 1, pointScratch);
    getRenderer(L).drawPolyline(pointScratch, lua::Stack::read<float>(L, 2), lua::Stack::read<haylen::math::Color>(L, 3), lua_toboolean(L, 4) != 0, lua::TypeConverter2D::readDrawOrder(L, 5));
    return 0;
}

// Draws triangles with `drawMesh(texture or nil, {{x, y, u, v, color}, ...}, {1, 2, 3, ...}, options)`, whose options take `fadeEdges` and the keys of the draw order.
int Graphics2DBinding::drawMesh(lua_State* L) {
    const haylen::graphics::Texture texture = lua_isnil(L, 1) ? haylen::graphics::Texture{} : lua::Stack::read<haylen::graphics::Texture>(L, 1);
    std::vector<haylen::graphics2d::MeshVertex2D>& vertices = meshVertices;
    std::vector<std::uint32_t>& indices = meshIndices;
    Mesh2DBinding::readVertices(L, 2, vertices);
    Mesh2DBinding::readIndices(L, 3, indices);
    bool fadeEdges = true;
    if (lua_istable(L, 4)) {
        // clang-format off
        lua::Table::readFields(L, 4, kMeshFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &fadeEdges](std::string_view key) {
            lua::Table::readValue(L, key, fadeEdges);
        });
        // clang-format on
    }

    getRenderer(L).drawMesh(texture, vertices, indices, {.order = lua::TypeConverter2D::readDrawOrder(L, 4, {kMeshFields}), .fadeEdges = fadeEdges});
    return 0;
}

// Draws text with `drawText(font, text, x, y, style)`, where the font is a `Font`, a `FontFamily` or `nil` for the default font, and the style also takes the keys of the draw order and the `colors` of ranges of the text. A family draws what its faces lack from its fallbacks. A `TextLayout` of `haylen.text` draws with `drawText(layout, x, y, style)`, whose style gives the paint of the text, its colors and the draw order.
int Graphics2DBinding::drawText(lua_State* L) {
    if (const haylen::text::Layout* layout = lua::Userdata::test<const haylen::text::Layout>(L, 1)) {
        const haylen::math::Vec2 at{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
        const haylen::text::Style paint = lua::TypeConverter::readTextStyle(L, 4, {lua::TypeConverter2D::kDrawOrderFields, lua::text::ColorRunReader::kFields});
        const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 4, {lua::TypeConverter::kTextStyleFields, lua::text::ColorRunReader::kFields});
        lua::text::ColorRunReader::read(L, 4, colorRuns);
        getRenderer(L).drawText(*layout, at, paint, colorRuns, order);
        return 0;
    }

    const std::string_view content = lua::Stack::read<std::string_view>(L, 2);
    const haylen::math::Vec2 position{lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)};
    const haylen::text::Style style = lua::TypeConverter::readTextStyle(L, 5, {lua::TypeConverter2D::kDrawOrderFields, lua::text::ColorRunReader::kFields});
    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 5, {lua::TypeConverter::kTextStyleFields, lua::text::ColorRunReader::kFields});
    lua::text::ColorRunReader::read(L, 5, colorRuns);
    haylen::text::FontFamily* family = lua::Userdata::test<haylen::text::FontFamily>(L, 1);
    const std::shared_ptr<const haylen::text::Layout> laid = family != nullptr ? family->layout(content, style) : fontArgument(L, 1).layout(content, style);
    getRenderer(L).drawText(*laid, position, style, colorRuns, order);
    return 0;
}

// Draws text along a text path with `drawTextOnPath(font, text, path, style)` or `drawTextOnPath(layout, path, style)`, whose fonts and style are those of `drawText`.
int Graphics2DBinding::drawTextOnPath(lua_State* L) {
    if (const haylen::text::Layout* layout = lua::Userdata::test<const haylen::text::Layout>(L, 1)) {
        const haylen::graphics2d::TextPath2D& path = lua::Userdata::check<haylen::graphics2d::TextPath2D>(L, 2);
        const haylen::text::Style paint = lua::TypeConverter::readTextStyle(L, 3, {lua::TypeConverter2D::kDrawOrderFields, lua::text::ColorRunReader::kFields});
        const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 3, {lua::TypeConverter::kTextStyleFields, lua::text::ColorRunReader::kFields});
        lua::text::ColorRunReader::read(L, 3, colorRuns);
        getRenderer(L).drawTextOnPath(*layout, path, paint, colorRuns, order);
        return 0;
    }

    const std::string_view content = lua::Stack::read<std::string_view>(L, 2);
    const haylen::graphics2d::TextPath2D& path = lua::Userdata::check<haylen::graphics2d::TextPath2D>(L, 3);
    const haylen::text::Style style = lua::TypeConverter::readTextStyle(L, 4, {lua::TypeConverter2D::kDrawOrderFields, lua::text::ColorRunReader::kFields});
    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 4, {lua::TypeConverter::kTextStyleFields, lua::text::ColorRunReader::kFields});
    lua::text::ColorRunReader::read(L, 4, colorRuns);
    haylen::text::FontFamily* family = lua::Userdata::test<haylen::text::FontFamily>(L, 1);
    const std::shared_ptr<const haylen::text::Layout> laid = family != nullptr ? family->layout(content, style) : fontArgument(L, 1).layout(content, style);
    getRenderer(L).drawTextOnPath(*laid, path, style, colorRuns, order);
    return 0;
}

// Measures text with the same font or family and style table `drawText` takes, whose draw order keys change nothing, so the size is the block `drawText` covers.
int Graphics2DBinding::measureText(lua_State* L) {
    const std::string_view content = lua::Stack::read<std::string_view>(L, 2);
    const haylen::text::Style style = lua::TypeConverter::readTextStyle(L, 3, {lua::TypeConverter2D::kDrawOrderFields});
    haylen::text::FontFamily* family = lua::Userdata::test<haylen::text::FontFamily>(L, 1);
    const haylen::math::Vec2 size = family != nullptr ? family->measure(content, style) : fontArgument(L, 1).measure(content, style);
    lua::Stack::push(L, size.x);
    lua::Stack::push(L, size.y);
    return 2;
}

// Draws a nine-slice with `drawNineSlice(slice, rect, color, options)`, whose options hold the border scale and the draw order.
int Graphics2DBinding::drawNineSlice(lua_State* L) {
    const haylen::math::Color color = lua_isnoneornil(L, 3) ? haylen::math::Color::white() : lua::Stack::read<haylen::math::Color>(L, 3);
    float borderScale = 1.0F;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 4, kNineSliceDrawFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &borderScale](std::string_view key) {
            lua::Table::readValue(L, key, borderScale);
        });
        // clang-format on
    }

    getRenderer(L).drawNineSlice(lua::Userdata::check<haylen::graphics2d::NineSlice2D>(L, 1), lua::Stack::read<haylen::math::Rect2D>(L, 2), color, {.order = lua::TypeConverter2D::readDrawOrder(L, 4, {kNineSliceDrawFields}), .borderScale = borderScale});
    return 0;
}

// Draws a `Light`, or a table with the properties of one, with `drawLight(light)`.
int Graphics2DBinding::drawLight(lua_State* L) {
    getRenderer(L).drawLight(lua::lighting2d::Light2DBinding::read(L, 1));
    return 0;
}

// Draws an `Occluder`, or a table with the properties of one, with `drawOccluder(occluder)`.
int Graphics2DBinding::drawOccluder(lua_State* L) {
    if (const haylen::lighting2d::Occluder2D* occluder = lua::Userdata::test<haylen::lighting2d::Occluder2D>(L, 1)) {
        getRenderer(L).drawOccluder(*occluder);
        return 0;
    }

    lua::lighting2d::Occluder2DBinding::read(L, 1, occluderScratch);
    getRenderer(L).drawOccluder(occluderScratch);
    return 0;
}

// Draws metaballs with `drawMetaballs({x1, y1, x2, y2, ...}, radius, {color, outlineColor, outlineWidth, threshold, layer, depth, ...})`, whose flat list of positions needs no table per point.
int Graphics2DBinding::drawMetaballs(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, 1));
    luaL_argcheck(L, count % 2 == 0, 1, "metaball positions need two numbers per point");
    std::vector<haylen::math::Vec2>& points = pointScratch;
    points.resize(count / 2);
    for (std::size_t point = 0; point < points.size(); ++point) {
        lua_rawgeti(L, 1, static_cast<lua_Integer>(point * 2 + 1));
        lua_rawgeti(L, 1, static_cast<lua_Integer>(point * 2 + 2));
        points[point] = {lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -2)), lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -1))};
        lua_pop(L, 2);
    }

    haylen::graphics2d::Renderer2D::MetaballStyle style;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 3, kMetaballFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &style](std::string_view key) {
            if (key == "color") {
                lua::Table::readValue(L, key, style.color);
            } else if (key == "outlineColor") {
                lua::Table::readValue(L, key, style.outlineColor);
            } else if (key == "outlineWidth") {
                lua::Table::readValue(L, key, style.outlineWidth);
            } else if (key == "threshold") {
                lua::Table::readValue(L, key, style.threshold);
            }
        });
        // clang-format on
    }

    getRenderer(L).drawMetaballs(points, lua::Stack::read<float>(L, 2), style, lua::TypeConverter2D::readDrawOrder(L, 3, {kMetaballFields}));
    return 0;
}

// Blends two textures with `drawImageBlend(from, to, rect, {pattern = 'dissolve', progress = 0.5, center = {0.5, 0.5}, cellSize, blockSize, color, reversed, angle, layer, depth, ...})`.
int Graphics2DBinding::drawImageBlend(lua_State* L) {
    haylen::graphics2d::ImageBlend2D blend{.from = lua::Stack::read<haylen::graphics::Texture>(L, 1), .to = lua::Stack::read<haylen::graphics::Texture>(L, 2), .area = lua::Stack::read<haylen::math::Rect2D>(L, 3)};
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 4, kImageBlendFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &blend](std::string_view key) {
            if (key == "pattern") {
                lua::Table::readValue(L, key, blend.pattern);
            } else if (key == "progress") {
                lua::Table::readValue(L, key, blend.progress);
            } else if (key == "center") {
                lua::Table::readValue(L, key, blend.center);
            } else if (key == "cellSize") {
                lua::Table::readValue(L, key, blend.cellSize);
            } else if (key == "blockSize") {
                lua::Table::readValue(L, key, blend.blockSize);
            } else if (key == "color") {
                lua::Table::readValue(L, key, blend.color);
            } else if (key == "reversed") {
                lua::Table::readValue(L, key, blend.reversed);
            } else if (key == "angle") {
                lua::Table::readValue(L, key, blend.angle);
            }
        });
        // clang-format on
    }

    getRenderer(L).drawImageBlend(blend, lua::TypeConverter2D::readDrawOrder(L, 4, {kImageBlendFields}));
    return 0;
}

// Clips the draws that follow with `pushClip(rect, radius)`, whose corners round by the radius, in the coordinates of the pushed transforms.
int Graphics2DBinding::pushClip(lua_State* L) {
    const float radius = lua_isnoneornil(L, 2) ? 0.0F : lua::Stack::read<float>(L, 2);
    getRenderer(L).pushClip(lua::Stack::read<haylen::math::Rect2D>(L, 1), radius);
    return 0;
}

int Graphics2DBinding::popClip(lua_State* L) {
    getRenderer(L).popClip();
    return 0;
}

int Graphics2DBinding::pushTransform(lua_State* L) {
    getRenderer(L).pushTransform(lua::Stack::read<haylen::math::Transform2D>(L, 1));
    return 0;
}

int Graphics2DBinding::popTransform(lua_State* L) {
    getRenderer(L).popTransform();
    return 0;
}

int Graphics2DBinding::pushTint(lua_State* L) {
    getRenderer(L).pushTint(lua::Stack::read<haylen::math::Color>(L, 1));
    return 0;
}

int Graphics2DBinding::popTint(lua_State* L) {
    getRenderer(L).popTint();
    return 0;
}

int Graphics2DBinding::pushFade(lua_State* L) {
    const auto rect = lua::Stack::read<haylen::math::Rect2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    haylen::graphics2d::Renderer2D::Fade fade;
    // clang-format off
    lua::Table::readFields(L, 2, kFadeFields, {}, [L, &fade](std::string_view key) {
        if (key == "length") {
            lua::Table::readValue(L, key, fade.length);
        } else if (key == "left") {
            lua::Table::readValue(L, key, fade.left);
        } else if (key == "top") {
            lua::Table::readValue(L, key, fade.top);
        } else if (key == "right") {
            lua::Table::readValue(L, key, fade.right);
        } else {
            lua::Table::readValue(L, key, fade.bottom);
        }
    });
    // clang-format on
    getRenderer(L).pushFade(rect, fade);
    return 0;
}

int Graphics2DBinding::popFade(lua_State* L) {
    getRenderer(L).popFade();
    return 0;
}

int Graphics2DBinding::pushLayerOffset(lua_State* L) {
    getRenderer(L).pushLayerOffset(lua::Stack::read<int>(L, 1));
    return 0;
}

int Graphics2DBinding::popLayerOffset(lua_State* L) {
    getRenderer(L).popLayerOffset();
    return 0;
}

int Graphics2DBinding::debugView(lua_State* L) {
    lua::Converter<haylen::graphics2d::DebugView2D>::push(L, getRenderer(L).getDebugView());
    return 1;
}

int Graphics2DBinding::setDebugView(lua_State* L) {
    getRenderer(L).setDebugView(lua::Converter<haylen::graphics2d::DebugView2D>::read(L, 1));
    return 0;
}

int Graphics2DBinding::stats(lua_State* L) {
    const haylen::graphics2d::Renderer2D::Stats& current = getRenderer(L).getStats();
    lua_createtable(L, 0, 13);
    const std::array<std::pair<const char*, std::size_t>, 13> values{{
        {"canvases", current.canvases},
        {"passes", current.passes},
        {"drawCalls", current.drawCalls},
        {"sprites", current.sprites},
        {"instances", current.instances},
        {"vertices", current.vertices},
        {"indices", current.indices},
        {"pathBuilds", current.pathBuilds},
        {"lights", current.lights},
        {"occluders", current.occluders},
        {"shadows", current.shadows},
        {"textureSwitches", current.textureSwitches},
        {"uploadedBytes", current.uploadedBytes},
    }};
    for (const auto& [name, value] : values) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, name);
    }

    return 1;
}

// Returns the textured quads and text blocks of the open canvas as a list of `{x, y, width, height, text, label}` bounds.
int Graphics2DBinding::drawn(lua_State* L) {
    lua_newtable(L);
    lua_Integer count = 0;
    // clang-format off
    getRenderer(L).visitDrawn([L, &count](const haylen::graphics2d::Renderer2D::Drawn& item) {
        const haylen::math::Rect2D bounds = haylen::math::Geometry2D::bounds(item.corners);
        lua_createtable(L, 0, 6);
        lua::Stack::push(L, bounds.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, bounds.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, bounds.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, bounds.height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, item.text);
        lua_setfield(L, -2, "text");
        if (!item.label.empty()) {
            lua::Stack::push(L, item.label);
            lua_setfield(L, -2, "label");
        }

        lua_rawseti(L, -2, ++count);
    });
    // clang-format on
    return 1;
}

int Graphics2DBinding::canvasBounds(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getCanvasBounds());
    return 1;
}

int Graphics2DBinding::drawBounds(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getDrawBounds());
    return 1;
}

int Graphics2DBinding::canvasUnitSize(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getCanvasUnitSize());
    return 1;
}

int Graphics2DBinding::canvasLit(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).isCanvasLit());
    return 1;
}

int Graphics2DBinding::canvasKind(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getCanvasKind());
    return 1;
}

int Graphics2DBinding::canvasOptions(lua_State* L) {
    const haylen::graphics2d::Renderer2D::CanvasOptions& options = getRenderer(L).getCanvasOptions();
    lua_createtable(L, 0, static_cast<int>(kCanvasFields.size()));
    lua::Stack::push(L, options.sort);
    lua_setfield(L, -2, "sort");
    lua::Stack::push(L, options.order);
    lua_setfield(L, -2, "order");
    lua::Stack::push(L, options.visibilityMask);
    lua_setfield(L, -2, "visibilityMask");
    lua::Stack::push(L, options.ambientLight);
    lua_setfield(L, -2, "ambientLight");
    lua::Stack::push(L, options.clear);
    lua_setfield(L, -2, "clear");
    lua::Stack::push(L, options.highDynamicRange);
    lua_setfield(L, -2, "highDynamicRange");
    lua::Stack::push(L, options.toneMapping);
    lua_setfield(L, -2, "toneMapping");
    lua::Stack::push(L, options.exposure);
    lua_setfield(L, -2, "exposure");
    lua::Stack::push(L, options.whitePoint);
    lua_setfield(L, -2, "whitePoint");
    lua::Stack::push(L, options.debugDrawings);
    lua_setfield(L, -2, "debugDrawings");

    if (options.postProcess) {
        pushPostProcess(L, *options.postProcess);
        lua_setfield(L, -2, "postProcess");
    }

    return 1;
}

void Graphics2DBinding::pushPostProcess(lua_State* L, const haylen::graphics2d::PostProcess2D& process) {
    lua_createtable(L, 0, static_cast<int>(kPostProcessFields.size()));
    lua::Stack::push(L, process.tint);
    lua_setfield(L, -2, "tint");
    lua::Stack::push(L, process.saturation);
    lua_setfield(L, -2, "saturation");
    lua::Stack::push(L, process.brightness);
    lua_setfield(L, -2, "brightness");
    lua::Stack::push(L, process.contrast);
    lua_setfield(L, -2, "contrast");
    lua::Stack::push(L, process.vignetteStrength);
    lua_setfield(L, -2, "vignetteStrength");
    lua::Stack::push(L, process.vignetteRadius);
    lua_setfield(L, -2, "vignetteRadius");
    lua::Stack::push(L, process.vignetteSoftness);
    lua_setfield(L, -2, "vignetteSoftness");
    lua::Stack::push(L, process.fade);
    lua_setfield(L, -2, "fade");
    lua::Stack::push(L, process.distortion);
    lua_setfield(L, -2, "distortion");
    lua::Stack::push(L, process.chromaticAberration);
    lua_setfield(L, -2, "chromaticAberration");
    lua::Stack::push(L, process.pixelate);
    lua_setfield(L, -2, "pixelate");
    BlurMap2DBinding::push(L, process.blur, process.blurMap);
    lua_setfield(L, -2, "blur");
    lua::Stack::push(L, process.bloomStrength);
    lua_setfield(L, -2, "bloomStrength");
    lua::Stack::push(L, process.bloomThreshold);
    lua_setfield(L, -2, "bloomThreshold");
    lua::Stack::push(L, process.bloomRadius);
    lua_setfield(L, -2, "bloomRadius");
    lua::Stack::push(L, process.colorLutStrength);
    lua_setfield(L, -2, "colorLutStrength");
    lua::Stack::push(L, process.colorVision);
    lua_setfield(L, -2, "colorVision");
    lua::Stack::push(L, process.correctColorVision);
    lua_setfield(L, -2, "correctColorVision");
    lua::Stack::push(L, process.grain);
    lua_setfield(L, -2, "grain");
    lua::Stack::push(L, process.dither);
    lua_setfield(L, -2, "dither");
    lua::Stack::push(L, process.materials);
    lua_setfield(L, -2, "materials");

    if (process.colorLut.isValid()) {
        lua::Stack::push(L, process.colorLut);
        lua_setfield(L, -2, "colorLut");
    }
}

int Graphics2DBinding::lightTexture(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).getLightTexture());
    return 1;
}

int Graphics2DBinding::hdrLighting(lua_State* L) {
    lua::Stack::push(L, getRenderer(L).isHdrLighting());
    return 1;
}

int Graphics2DBinding::defaultFont(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getDefaultFont());
    return 1;
}

int Graphics2DBinding::componentSprite(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Userdata::emplace<haylen::graphics2d::Sprite2D>(L, lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().getSprite(component));
    return 1;
}

int Graphics2DBinding::setComponentSprite(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().setSprite(component, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 2));
    return 0;
}

int Graphics2DBinding::setComponentTexture(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().setTexture(component, lua::Stack::read<haylen::graphics::Texture>(L, 2));
    return 0;
}

int Graphics2DBinding::setComponentFont(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().setFont(component, lua::Userdata::checkShared<haylen::text::Font>(L, 2));
    return 0;
}

// Hands the nodes of a tree a pointer that the app aims with `point(tree, position, kind[, {id, device, button}])`, such as the cursor of a gamepad, and returns whether a node with a `pointer2d` component takes it.
int Graphics2DBinding::point(lua_State* L) {
    haylen::nodes2d::NodeTree2D& tree = lua::nodes2d::Nodes2DBinding::checkTree(L, 1);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    haylen::ui::PointerEvent event;
    event.kind = lua::Stack::read<haylen::ui::PointerEvent::Kind>(L, 3);
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 4, {lua::ui::SurfaceBinding::kPointerOptions})) {
        lua::ui::SurfaceBinding::readPointerOptions(*fields, event);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().point(tree, event, position));
    return 1;
}

int Graphics2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"debugView", &lua::Binding::native<&debugView>}, {"setDebugView", &lua::Binding::native<&setDebugView>}, {"point", &lua::Binding::native<&point>}, {"pointer", &lua::Binding::native<&Pointer2DBinding::create>}, {"newSprite", &lua::Binding::native<&newSprite>}, {"newSpriteBatch", &lua::Binding::native<&newSpriteBatch>}, {"newTileLayer", &lua::Binding::native<&TileLayer2DBinding::create>}, {"newTileMapRenderer", &lua::Binding::native<&TileMapRenderer2DBinding::create>}, {"newMesh", &lua::Binding::native<&Mesh2DBinding::create>}, {"newCameraRig", &lua::Binding::native<&CameraRig2DBinding::create>}, {"newPixelCanvas", &lua::Binding::native<&PixelCanvas2DBinding::create>}, {"newGridMesh", &lua::Binding::native<&Mesh2DBinding::createGrid>}, {"newPath", &lua::Binding::native<&Path2DBinding::create>}, {"newPolygon", &lua::Binding::native<&PolygonShape2DBinding::create>}, {"newMorph", &lua::Binding::native<&PolygonShape2DBinding::createMorph>}, {"newCamera", &lua::Binding::native<&newCamera>}, {"newNineSlice", &lua::Binding::native<&newNineSlice>}, {"newParallax", &lua::Binding::native<&newParallax>}, {"blendCameras", &lua::Binding::native<&blendCameras>}, {"beginWorld", &lua::Binding::native<&beginWorld>}, {"beginScreen", &lua::Binding::native<&beginScreen>}, {"beginTarget", &lua::Binding::native<&beginTarget>}, {"draw", &lua::Binding::native<&draw>}, {"drawVector", &lua::Binding::native<&drawVector>}, {"drawBatch", &lua::Binding::native<&drawBatch>}, {"drawStatic", &lua::Binding::native<&drawStatic>}, {"drawSpriteBuffer", &lua::Binding::native<&BufferDraw2DBinding::drawSpriteBuffer>}, {"drawMeshBuffer", &lua::Binding::native<&BufferDraw2DBinding::drawMeshBuffer>}, {"drawLightBuffer", &lua::Binding::native<&BufferDraw2DBinding::drawLightBuffer>}, {"packSprite", &lua::Binding::native<&BufferDraw2DBinding::packSprite>}, {"packMeshVertex", &lua::Binding::native<&BufferDraw2DBinding::packMeshVertex>}, {"packLight", &lua::Binding::native<&BufferDraw2DBinding::packLight>}, {"pixelSize", &lua::Binding::native<&BufferDraw2DBinding::pixelSize>}, {"drawRect", &lua::Binding::native<&drawRect>}, {"drawRectOutline", &lua::Binding::native<&drawRectOutline>}, {"drawLine", &lua::Binding::native<&drawLine>}, {"drawCircle", &lua::Binding::native<&drawCircle>}, {"drawEllipse", &lua::Binding::native<&drawEllipse>}, {"drawPoints", &lua::Binding::native<&drawPoints>}, {"drawRing", &lua::Binding::native<&drawRing>}, {"drawArc", &lua::Binding::native<&drawArc>}, {"drawShape", &lua::Binding::native<&drawShape>}, {"drawBox", &lua::Binding::native<&Box2DBinding::drawBox>}, {"drawGlass", &lua::Binding::native<&Glass2DBinding::drawGlass>}, {"newDistanceField", &lua::Binding::native<&DistanceField2DBinding::create>}, {"drawDistanceField", &lua::Binding::native<&DistanceField2DBinding::draw>}, {"drawPolygon", &lua::Binding::native<&drawPolygon>}, {"drawPolyline", &lua::Binding::native<&drawPolyline>}, {"drawMesh", &lua::Binding::native<&drawMesh>}, {"drawStroke", &lua::Binding::native<&Stroke2DBinding::drawStroke>}, {"drawText", &lua::Binding::native<&drawText>}, {"drawTextOnPath", &lua::Binding::native<&drawTextOnPath>}, {"newTextPath", &lua::Binding::native<&TextPath2DBinding::create>}, {"measureText", &lua::Binding::native<&measureText>}, {"drawNineSlice", &lua::Binding::native<&drawNineSlice>}, {"drawLight", &lua::Binding::native<&drawLight>}, {"drawOccluder", &lua::Binding::native<&drawOccluder>}, {"drawMetaballs", &lua::Binding::native<&drawMetaballs>}, {"newMaterial", &lua::Binding::native<&Material2DBinding::newMaterial>}, {"drawImageBlend", &lua::Binding::native<&drawImageBlend>}, {"pushClip", &lua::Binding::native<&pushClip>}, {"popClip", &lua::Binding::native<&popClip>}, {"pushTransform", &lua::Binding::native<&pushTransform>}, {"popTransform", &lua::Binding::native<&popTransform>}, {"pushTint", &lua::Binding::native<&pushTint>}, {"popTint", &lua::Binding::native<&popTint>}, {"pushFade", &lua::Binding::native<&pushFade>}, {"popFade", &lua::Binding::native<&popFade>}, {"pushLayerOffset", &lua::Binding::native<&pushLayerOffset>}, {"beginGroup", &lua::Binding::native<&Group2DBinding::beginGroup>}, {"endGroup", &lua::Binding::native<&Group2DBinding::endGroup>}, {"pushMask", &lua::Binding::native<&Group2DBinding::pushMask>}, {"popMask", &lua::Binding::native<&Group2DBinding::popMask>}, {"popLayerOffset", &lua::Binding::native<&popLayerOffset>}, {"stats", &lua::Binding::native<&stats>}, {"drawn", &lua::Binding::native<&drawn>}, {"addCanvasOverlay", &lua::Binding::native<&addCanvasOverlay>}, {"addDebugDrawer", &lua::Binding::native<&addDebugDrawer>}, {"canvasBounds", &lua::Binding::native<&canvasBounds>}, {"drawBounds", &lua::Binding::native<&drawBounds>}, {"canvasUnitSize", &lua::Binding::native<&canvasUnitSize>}, {"canvasLit", &lua::Binding::native<&canvasLit>}, {"canvasKind", &lua::Binding::native<&canvasKind>}, {"canvasOptions", &lua::Binding::native<&canvasOptions>}, {"lightTexture", &lua::Binding::native<&lightTexture>}, {"hdrLighting", &lua::Binding::native<&hdrLighting>}, {"defaultFont", &lua::Binding::native<&defaultFont>}, {"sprite", &lua::Binding::native<&componentSprite>}, {"setSprite", &lua::Binding::native<&setComponentSprite>}, {"setTexture", &lua::Binding::native<&setComponentTexture>}, {"setFont", &lua::Binding::native<&setComponentFont>}, {"newRichText", &lua::Binding::native<&RichText2DBinding::newRichText>}, {"escapeRichText", &lua::Binding::native<&RichText2DBinding::escapeRichText>}, {"drawRichText", &lua::Binding::native<&RichText2DBinding::drawRichText>}, {"drawRichTextOnPath", &lua::Binding::native<&RichText2DBinding::drawRichTextOnPath>}, {"measureRichText", &lua::Binding::native<&RichText2DBinding::measureRichText>}, {"addTextEffect", &lua::Binding::native<&RichText2DBinding::addTextEffect>}, {"addTextIcon", &lua::Binding::native<&RichText2DBinding::addTextIcon>}, {"textEffectNames", &lua::Binding::native<&RichText2DBinding::textEffectNames>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Graphics2DBinding::install(lua_State* L) {
    NineSlice2DBinding::install(L);
    Material2DBinding::install(L);
    SpriteBatch2DBinding::install(L);
    TileLayer2DBinding::install(L);
    TileMapRenderer2DBinding::install(L);
    Mesh2DBinding::install(L);
    Path2DBinding::install(L);
    TextPath2DBinding::install(L);
    DistanceField2DBinding::install(L);
    CameraRig2DBinding::install(L);
    PixelCanvas2DBinding::install(L);
    Pointer2DBinding::install(L);
    PolygonShape2DBinding::install(L);
    Sprite2DBinding::install(L);
    Camera2DBinding::install(L);
    Parallax2DBinding::install(L);
    RichText2DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::graphics2d
