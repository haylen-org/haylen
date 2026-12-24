#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics2d {

// Describes how a buffer of floats holds sprites: every sprite takes one float for each field, in the order of the fields, and the template sprite and its data give every value the fields leave out. Sprite batches and `drawBatch` read buffers through it, so scripts move thousands of sprites without a table for each one. The texture field counts the textures of a batch from 1, like the sprite tables of Lua, so a buffer that scripts fill reads the same from both languages.
class SpriteLayout2D final {
  public:
    enum class Field : std::uint8_t {
        X,
        Y,
        Width,
        Height,
        Rotation,
        Tilt,
        PivotX,
        PivotY,
        Red,
        Green,
        Blue,
        Alpha,
        SourceX,
        SourceY,
        SourceWidth,
        SourceHeight,
        Texture,
        Data1,
        Data2,
        Data3,
        Data4,
    };

    // Throws `std::invalid_argument` without fields or with a field that comes twice.
    explicit SpriteLayout2D(std::span<const Field> layoutFields, const SpriteInstance2D& sprite = {}, const SpriteData2D& data = {});

    [[nodiscard]] std::size_t getStride() const noexcept {
        return fieldCount;
    }

    // Tells whether the sprites have data, from a field of the data or from the template.
    [[nodiscard]] bool hasData() const noexcept {
        return dataFields || baseData != SpriteData2D{};
    }
    [[nodiscard]] bool hasDataFields() const noexcept {
        return dataFields;
    }

    // Returns how many whole sprites the values hold.
    [[nodiscard]] std::size_t getCount(std::span<const float> values) const noexcept {
        return values.size() / fieldCount;
    }

    // Returns the template sprite with the fields the values give the sprite at the index.
    [[nodiscard]] SpriteInstance2D makeSprite(std::span<const float> values, std::size_t index) const noexcept;

    // Returns the template data with the fields the values give the sprite at the index.
    [[nodiscard]] SpriteData2D makeData(std::span<const float> values, std::size_t index) const noexcept;

    // Copies the fields of the sprite at the index from the values into a sprite and its data, or from a sprite and its data into the values.
    void apply(std::span<const float> values, std::size_t index, SpriteInstance2D& sprite, SpriteData2D& data) const noexcept;
    void store(const SpriteInstance2D& sprite, const SpriteData2D& data, std::span<float> values, std::size_t index) const noexcept;

  private:
    [[nodiscard]] static bool isDataField(Field field) noexcept {
        return field >= Field::Texture;
    }
    static void setData(Field field, float value, SpriteData2D& data) noexcept;
    [[nodiscard]] static std::size_t dataSlot(Field field) noexcept;

    // Returns the value of the sprite a field names, writable when the sprite is.
    template <typename Sprite2D> [[nodiscard]] static auto& select(Field field, Sprite2D& sprite) noexcept {
        switch (field) {
        case Field::X:
            return sprite.position.x;
        case Field::Y:
            return sprite.position.y;
        case Field::Width:
            return sprite.size.x;
        case Field::Height:
            return sprite.size.y;
        case Field::Rotation:
            return sprite.rotation;
        case Field::Tilt:
            return sprite.tilt;
        case Field::PivotX:
            return sprite.pivot.x;
        case Field::PivotY:
            return sprite.pivot.y;
        case Field::Red:
            return sprite.color.r;
        case Field::Green:
            return sprite.color.g;
        case Field::Blue:
            return sprite.color.b;
        case Field::Alpha:
            return sprite.color.a;
        case Field::SourceX:
            return sprite.source.x;
        case Field::SourceY:
            return sprite.source.y;
        case Field::SourceWidth:
            return sprite.source.width;
        case Field::SourceHeight:
        case Field::Texture:
        case Field::Data1:
        case Field::Data2:
        case Field::Data3:
        case Field::Data4:
            break;
        }

        return sprite.source.height;
    }

    static constexpr std::size_t kFieldCount = static_cast<std::size_t>(Field::Data4) + 1;

    // A layout names each field once, so it holds its fields without allocating.
    std::array<Field, kFieldCount> fields{};
    std::size_t fieldCount = 0;
    SpriteInstance2D base;
    SpriteData2D baseData;
    bool dataFields = false;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::SpriteLayout2D::Field> : EnumTable<haylen::graphics2d::SpriteLayout2D::Field> {
    static constexpr std::array<Entry, 21> kNames{{
        {"x", Value::X}, {"y", Value::Y}, {"width", Value::Width}, {"height", Value::Height}, {"rotation", Value::Rotation}, {"tilt", Value::Tilt}, {"pivotX", Value::PivotX}, {"pivotY", Value::PivotY}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}, {"sourceX", Value::SourceX}, {"sourceY", Value::SourceY}, {"sourceWidth", Value::SourceWidth}, {"sourceHeight", Value::SourceHeight}, {"texture", Value::Texture}, {"data1", Value::Data1}, {"data2", Value::Data2}, {"data3", Value::Data3}, {"data4", Value::Data4},
    }};
};

} // namespace haylen::core
