#pragma once

#include <lua.hpp>

#include <array>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAtlas.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/2d/graphics/ImageBlend.hpp"
#include "haylen/2d/graphics/Material.hpp"
#include "haylen/2d/graphics/NineSlice.hpp"
#include "haylen/2d/graphics/Parallax.hpp"
#include "haylen/2d/graphics/PartColors.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/2d/graphics/Sprite.hpp"
#include "haylen/2d/graphics/SpriteBatch.hpp"
#include "haylen/2d/graphics/SpriteEffect.hpp"
#include "haylen/2d/graphics/SpriteInstance.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

// Reads the option tables of the types of 2D which the bindings of every 2D module share.
class TypeConverter2D final {
  public:
    static constexpr std::array<std::string_view, 15> kDrawOrderFields{"layer", "depth", "sortOffset", "sortId", "visibility", "blend", "material", "partMask", "normalMap", "specular", "shininess", "emission", "lightMask", "unshaded", "distortion"};
    static constexpr std::array<std::string_view, 8> kSpriteEffectFields{"dissolve", "dissolveEdge", "dissolveSize", "dissolveColor", "outlineWidth", "outlineColor", "glowSize", "glowColor"};
    static constexpr std::array<std::string_view, 14> kSpriteInstanceFields{"x", "y", "width", "height", "source", "pivotX", "pivotY", "rotation", "tilt", "color", "flash", "flipHorizontal", "flipVertical", "flipDiagonal"};
    static constexpr std::array<std::string_view, 4> kPartColorFields{"red", "green", "blue", "yellow"};
    static constexpr std::array<std::string_view, 11> kShapeFields{"kind", "polygon", "radius", "rotation", "startAngle", "sweep", "color", "texture", "borderWidth", "borderColor", "softness"};

    // Option readers accept `nil` for the defaults and reject keys outside their own fields and the extra fields the caller reads from the same table.
    [[nodiscard]] static haylen::graphics2d::DrawOrder readDrawOrder(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields = {});

    // Reads a sprite table over `base`. A sprite left without a size takes the size of its source, or of the whole texture when it has no source, like a sprite drawn with `graphics2d.draw`.
    [[nodiscard]] static haylen::graphics2d::SpriteInstance readSpriteInstance(lua_State* L, int index, const haylen::graphics::Texture& texture, haylen::graphics2d::SpriteInstance base = {}, std::initializer_list<Table::FieldNames> extraFields = {});

    // Reads the value on top of the stack into the field of the shape that the option names, one of `kShapeFields`, the options of `graphics2d.drawShape`.
    static void readShapeField(lua_State* L, std::string_view key, haylen::graphics2d::Shape& shape);

    // Returns the polygon on top of the stack, the value of the option `polygon` of a draw. Throws `std::invalid_argument` for any other value.
    [[nodiscard]] static std::shared_ptr<const haylen::graphics2d::PolygonShape2D> readPolygon(lua_State* L);

  private:
    static void readRadii(lua_State* L, std::array<float, 4>& radii);
};

template <> struct Type<haylen::graphics2d::Material> {
    static constexpr const char* kName = "haylen.Material";
    using Storage = haylen::graphics2d::Material;
};

template <> struct Type<haylen::animation2d::SpriteAnimation2D> {
    static constexpr const char* kName = "haylen.SpriteAnimation2D";
    using Storage = haylen::animation2d::SpriteAnimation2D;
};

template <> struct Type<haylen::animation2d::SpriteAnimator2D> {
    static constexpr const char* kName = "haylen.SpriteAnimator2D";
    using Storage = std::shared_ptr<haylen::animation2d::SpriteAnimator2D>;
};

template <> struct Type<haylen::animation2d::SpriteAtlas> {
    static constexpr const char* kName = "haylen.SpriteAtlas";
    using Storage = std::shared_ptr<haylen::animation2d::SpriteAtlas>;
};

template <> struct Type<haylen::graphics2d::Camera> {
    static constexpr const char* kName = "haylen.Camera";
    using Storage = haylen::graphics2d::Camera;
};

template <> struct Type<haylen::graphics2d::Parallax> {
    static constexpr const char* kName = "haylen.Parallax";
    using Storage = haylen::graphics2d::Parallax;
};

template <> struct Type<haylen::graphics2d::NineSlice> {
    static constexpr const char* kName = "haylen.NineSlice";
    using Storage = haylen::graphics2d::NineSlice;
};

template <> struct Type<haylen::graphics2d::Sprite> {
    static constexpr const char* kName = "haylen.Sprite";
    using Storage = haylen::graphics2d::Sprite;
};

template <> struct Type<haylen::graphics2d::SpriteBatch> {
    static constexpr const char* kName = "haylen.SpriteBatch";
    using Storage = std::shared_ptr<haylen::graphics2d::SpriteBatch>;
};

template <> struct Type<haylen::graphics2d::PolygonShape2D> {
    static constexpr const char* kName = "haylen.PolygonShape2D";
    using Storage = std::shared_ptr<haylen::graphics2d::PolygonShape2D>;
};

template <> struct Type<haylen::graphics2d::StaticSpriteBatch> {
    static constexpr const char* kName = "haylen.StaticSpriteBatch";
    using Storage = haylen::graphics2d::StaticSpriteBatch;
};

// Part colors accept a table with any of the colors `red`, `green`, `blue` and `yellow`, white where it has none, and push as a table with the four colors.
template <> struct Converter<haylen::graphics2d::PartColors> {
    static void push(lua_State* L, const haylen::graphics2d::PartColors& value);
    static haylen::graphics2d::PartColors read(lua_State* L, int index);
};

// Sprite effects accept a table with the keys `dissolve`, `dissolveEdge`, `dissolveSize`, `dissolveColor`, `outlineWidth`, `outlineColor`, `glowSize` and `glowColor`, the defaults where it has none, and push as a table with every key.
template <> struct Converter<haylen::graphics2d::SpriteEffect> {
    static void push(lua_State* L, const haylen::graphics2d::SpriteEffect& value);
    static haylen::graphics2d::SpriteEffect read(lua_State* L, int index);
};

} // namespace haylen::lua
