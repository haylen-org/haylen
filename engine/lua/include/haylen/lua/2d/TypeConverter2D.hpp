#pragma once

#include <lua.hpp>

#include <array>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/2d/animation/Animation.hpp"
#include "haylen/2d/animation/Animator.hpp"
#include "haylen/2d/animation/SpriteAtlas.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/2d/graphics/ImageBlend.hpp"
#include "haylen/2d/graphics/Material.hpp"
#include "haylen/2d/graphics/NineSlice.hpp"
#include "haylen/2d/graphics/Parallax.hpp"
#include "haylen/2d/graphics/PartColors.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SceneTransition.hpp"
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

// Reads the option tables of the types of 2D and holds the name tables of their enums, which the bindings of every 2D module share.
class TypeConverter2D final {
  public:
    static constexpr std::array<std::string_view, 15> kDrawOrderFields{"layer", "depth", "sortOffset", "sortId", "visibility", "blend", "material", "partMask", "normalMap", "specular", "shininess", "emission", "lightMask", "unshaded", "distortion"};
    static constexpr std::array<std::string_view, 8> kSpriteEffectFields{"dissolve", "dissolveEdge", "dissolveSize", "dissolveColor", "outlineWidth", "outlineColor", "glowSize", "glowColor"};
    static constexpr std::array<std::string_view, 14> kSpriteInstanceFields{"x", "y", "width", "height", "source", "pivotX", "pivotY", "rotation", "tilt", "color", "flash", "flipHorizontal", "flipVertical", "flipDiagonal"};
    static constexpr std::array<std::string_view, 4> kPartColorFields{"red", "green", "blue", "yellow"};

    static const TypeConverter::NameTable<haylen::graphics2d::Renderer2D::SortMode, 3> kSortModes;
    static const TypeConverter::NameTable<haylen::graphics2d::ImageBlend::Pattern, 6> kBlendPatterns;
    static const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Kind, 24> kTransitions;
    static const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Direction, 8> kDirections;

    // Option readers accept `nil` for the defaults and reject keys outside their own fields and the extra fields the caller reads from the same table.
    [[nodiscard]] static haylen::graphics2d::DrawOrder readDrawOrder(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields = {});

    // Reads a sprite table over `base`. A sprite left without a size takes the size of its source, or of the whole texture when it has no source, like a sprite drawn with `graphics.draw`.
    [[nodiscard]] static haylen::graphics2d::SpriteInstance readSpriteInstance(lua_State* L, int index, const haylen::graphics::Texture& texture, haylen::graphics2d::SpriteInstance base = {}, std::initializer_list<Table::FieldNames> extraFields = {});
};

template <> struct Type<haylen::graphics2d::Material> {
    static constexpr const char* name = "haylen.Material";
    using Storage = haylen::graphics2d::Material;
};

template <> struct Type<haylen::animation2d::Animation> {
    static constexpr const char* name = "haylen.Animation";
    using Storage = haylen::animation2d::Animation;
};

template <> struct Type<haylen::animation2d::Animator> {
    static constexpr const char* name = "haylen.Animator";
    using Storage = std::shared_ptr<haylen::animation2d::Animator>;
};

template <> struct Type<haylen::animation2d::SpriteAtlas> {
    static constexpr const char* name = "haylen.SpriteAtlas";
    using Storage = std::shared_ptr<haylen::animation2d::SpriteAtlas>;
};

template <> struct Type<haylen::graphics2d::Camera> {
    static constexpr const char* name = "haylen.Camera";
    using Storage = haylen::graphics2d::Camera;
};

template <> struct Type<haylen::graphics2d::Parallax> {
    static constexpr const char* name = "haylen.Parallax";
    using Storage = haylen::graphics2d::Parallax;
};

template <> struct Type<haylen::graphics2d::NineSlice> {
    static constexpr const char* name = "haylen.NineSlice";
    using Storage = haylen::graphics2d::NineSlice;
};

template <> struct Type<haylen::graphics2d::Sprite> {
    static constexpr const char* name = "haylen.Sprite";
    using Storage = haylen::graphics2d::Sprite;
};

template <> struct Type<haylen::graphics2d::SpriteBatch> {
    static constexpr const char* name = "haylen.SpriteBatch";
    using Storage = std::shared_ptr<haylen::graphics2d::SpriteBatch>;
};

template <> struct Type<haylen::graphics2d::StaticSpriteBatch> {
    static constexpr const char* name = "haylen.StaticSpriteBatch";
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

namespace haylen::core {

template <> struct EnumNames<haylen::animation2d::Animation::Loop> {
    static std::optional<haylen::animation2d::Animation::Loop> fromName(std::string_view name) {
        return haylen::animation2d::Animation::loopFromName(name);
    }
    static std::string_view name(haylen::animation2d::Animation::Loop value) {
        return haylen::animation2d::Animation::loopName(value);
    }
};

template <> struct EnumNames<haylen::graphics2d::Renderer2D::SortMode> {
    static std::optional<haylen::graphics2d::Renderer2D::SortMode> fromName(std::string_view name) {
        return lua::TypeConverter::fromTable(lua::TypeConverter2D::kSortModes, name);
    }
    static std::string_view name(haylen::graphics2d::Renderer2D::SortMode value) {
        return lua::TypeConverter::toName(lua::TypeConverter2D::kSortModes, value);
    }
};

template <> struct EnumNames<haylen::graphics2d::Camera::Anchor> {
    static std::optional<haylen::graphics2d::Camera::Anchor> fromName(std::string_view name) {
        return haylen::graphics2d::Camera::anchorFromName(name);
    }
    static std::string_view name(haylen::graphics2d::Camera::Anchor value) {
        return haylen::graphics2d::Camera::anchorName(value);
    }
};

template <> struct EnumNames<haylen::graphics2d::ImageBlend::Pattern> {
    static std::optional<haylen::graphics2d::ImageBlend::Pattern> fromName(std::string_view name) {
        return lua::TypeConverter::fromTable(lua::TypeConverter2D::kBlendPatterns, name);
    }
    static std::string_view name(haylen::graphics2d::ImageBlend::Pattern value) {
        return lua::TypeConverter::toName(lua::TypeConverter2D::kBlendPatterns, value);
    }
};

template <> struct EnumNames<haylen::graphics2d::SceneTransition::Kind> {
    static std::optional<haylen::graphics2d::SceneTransition::Kind> fromName(std::string_view name) {
        return lua::TypeConverter::fromTable(lua::TypeConverter2D::kTransitions, name);
    }
    static std::string_view name(haylen::graphics2d::SceneTransition::Kind value) {
        return lua::TypeConverter::toName(lua::TypeConverter2D::kTransitions, value);
    }
};

template <> struct EnumNames<haylen::graphics2d::SceneTransition::Direction> {
    static std::optional<haylen::graphics2d::SceneTransition::Direction> fromName(std::string_view name) {
        return lua::TypeConverter::fromTable(lua::TypeConverter2D::kDirections, name);
    }
    static std::string_view name(haylen::graphics2d::SceneTransition::Direction value) {
        return lua::TypeConverter::toName(lua::TypeConverter2D::kDirections, value);
    }
};

template <> struct EnumNames<haylen::graphics2d::NineSlice::Fill> {
    static std::optional<haylen::graphics2d::NineSlice::Fill> fromName(std::string_view name) {
        return haylen::graphics2d::NineSlice::fillFromName(name);
    }
    static std::string_view name(haylen::graphics2d::NineSlice::Fill value) {
        return haylen::graphics2d::NineSlice::fillName(value);
    }
};

} // namespace haylen::core
