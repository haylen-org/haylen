#include "haylen/2d/graphics/SpriteLayout2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::graphics2d {

SpriteLayout2D::SpriteLayout2D(std::span<const Field> layoutFields, const SpriteInstance2D& sprite, const SpriteData2D& data) : base(sprite), baseData(data) {
    if (layoutFields.empty()) {
        throw std::invalid_argument("A sprite layout needs at least one field.");
    }

    // A field that comes twice stops the copy before it passes the room for every field once.
    for (const Field field : layoutFields) {
        const auto named = fields.begin() + static_cast<std::ptrdiff_t>(fieldCount);
        if (std::find(fields.begin(), named, field) != named) {
            throw std::invalid_argument(std::format("A sprite layout names each field once, and \"{}\" comes twice.", core::EnumNames<Field>::name(field)));
        }

        fields[fieldCount] = field;
        ++fieldCount;
    }

    dataFields = std::any_of(fields.begin(), fields.begin() + static_cast<std::ptrdiff_t>(fieldCount), &SpriteLayout2D::isDataField);
}

SpriteInstance2D SpriteLayout2D::makeSprite(std::span<const float> values, std::size_t index) const noexcept {
    SpriteInstance2D sprite = base;
    const float* source = values.data() + index * fieldCount;
    for (std::size_t field = 0; field < fieldCount; ++field) {
        if (!isDataField(fields[field])) {
            select(fields[field], sprite) = source[field];
        }
    }

    return sprite;
}

SpriteData2D SpriteLayout2D::makeData(std::span<const float> values, std::size_t index) const noexcept {
    SpriteData2D data = baseData;
    const float* source = values.data() + index * fieldCount;
    for (std::size_t field = 0; field < fieldCount; ++field) {
        if (isDataField(fields[field])) {
            setData(fields[field], source[field], data);
        }
    }

    return data;
}

void SpriteLayout2D::apply(std::span<const float> values, std::size_t index, SpriteInstance2D& sprite, SpriteData2D& data) const noexcept {
    const float* source = values.data() + index * fieldCount;
    for (std::size_t field = 0; field < fieldCount; ++field) {
        if (isDataField(fields[field])) {
            setData(fields[field], source[field], data);
        } else {
            select(fields[field], sprite) = source[field];
        }
    }
}

void SpriteLayout2D::store(const SpriteInstance2D& sprite, const SpriteData2D& data, std::span<float> values, std::size_t index) const noexcept {
    float* target = values.data() + index * fieldCount;
    for (std::size_t field = 0; field < fieldCount; ++field) {
        if (fields[field] == Field::Texture) {
            target[field] = static_cast<float>(data.texture) + 1.0F;
        } else if (isDataField(fields[field])) {
            target[field] = data.values[dataSlot(fields[field])];
        } else {
            target[field] = select(fields[field], sprite);
        }
    }
}

// The texture counts from 1 in the values, and a value outside the textures a byte can name stays at its nearest end and one that is not a number at the last, so the draw names the texture it lacks.
void SpriteLayout2D::setData(Field field, float value, SpriteData2D& data) noexcept {
    if (field == Field::Texture) {
        data.texture = static_cast<std::uint8_t>(std::lround(value <= 256.0F ? std::max(value, 1.0F) : 256.0F) - 1);
        return;
    }

    data.values[dataSlot(field)] = value;
}

std::size_t SpriteLayout2D::dataSlot(Field field) noexcept {
    return static_cast<std::size_t>(field) - static_cast<std::size_t>(Field::Data1);
}

} // namespace haylen::graphics2d
