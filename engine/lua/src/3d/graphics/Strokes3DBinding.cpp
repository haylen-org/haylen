#include "3d/graphics/Strokes3DBinding.hpp"

#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::graphics3d {

using haylen::math::Color;
using haylen::math::Vec3;

void Strokes3DBinding::readDraw(const lua::Options& fields, haylen::graphics3d::DrawOptions3D& draw) {
    fields.read("screenSize", draw.screenSize);
    fields.read("depthTest", draw.depthTest);
    fields.read("lit", draw.lit);
    fields.read("toneMapped", draw.toneMapped);
    fields.read("fog", draw.fog);
    fields.read("renderOrder", draw.renderOrder);
    fields.read("layers", draw.layers);
    fields.read("castsShadows", draw.castsShadows);
    fields.read("receivesShadows", draw.receivesShadows);
    fields.read("visible", draw.visible);
    fields.read("pickable", draw.pickable);
}

void Strokes3DBinding::refuseData(lua_State* L, const lua::Options& fields, lua::Table::FieldNames names, std::string_view kind) {
    for (const std::string_view name : names) {
        if (fields.push(name.data())) {
            lua_pop(L, 1);
            throw std::invalid_argument(std::format("{} with \"data\" share everything about the points of others, so they take no \"{}\" of their own.", kind, name));
        }
    }
}

std::optional<std::size_t> Strokes3DBinding::readCount(lua_State* L, const lua::Options& fields) {
    if (!fields.push("count")) {
        return std::nullopt;
    }

    const auto count = lua::ValueCheck::inField("count", [L] { return lua::Stack::read<std::uint32_t>(L, -1); });
    lua_pop(L, 1);
    return count;
}

template <std::size_t Numbers, typename Value, typename Make> void Strokes3DBinding::readEntries(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<Value>& into, Make make) {
    into.clear();
    if (!fields.push(name)) {
        return;
    }

    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, -1)) {
        const std::span<const float> values = buffer->getValues();
        const std::size_t entries = count.value_or(values.size() / Numbers);
        if (entries > values.size() / Numbers || (!count && values.size() % Numbers != 0)) {
            throw std::invalid_argument(std::format("The float buffer of \"{}\" holds {} numbers, where each entry takes {}. Give a buffer with every entry, and how many of them count as \"count\" when it holds room for more.", name, values.size(), Numbers));
        }

        into.reserve(entries);
        for (std::size_t entry = 0; entry < entries; ++entry) {
            into.push_back(make(values.subspan(entry * Numbers, Numbers)));
        }

        lua_pop(L, 1);
        return;
    }

    lua::ValueCheck::inField(name, [L, &into] { lua::Converter<std::vector<Value>>::readInto(L, -1, into); });
    lua_pop(L, 1);
    if (count && *count > into.size()) {
        throw std::invalid_argument(std::format("The list \"{}\" holds {} entries, which is fewer than the \"count\" of {}.", name, into.size(), *count));
    }

    into.resize(count.value_or(into.size()));
}

void Strokes3DBinding::readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<Vec3>& into) {
    readEntries<3>(L, fields, name, count, into, [](std::span<const float> values) { return Vec3{values[0], values[1], values[2]}; });
}

void Strokes3DBinding::readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<Color>& into) {
    readEntries<4>(L, fields, name, count, into, [](std::span<const float> values) { return Color{values[0], values[1], values[2], values[3]}; });
}

void Strokes3DBinding::readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<float>& into) {
    readEntries<1>(L, fields, name, count, into, [](std::span<const float> values) { return values[0]; });
}

} // namespace haylen::lua::graphics3d
