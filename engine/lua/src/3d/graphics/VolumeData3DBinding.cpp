#include "3d/graphics/VolumeData3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::graphics3d {

VolumeData3DBinding::Source VolumeData3DBinding::readSource(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    Source source;
    fields.read("width", source.size.width);
    fields.read("height", source.size.height);
    fields.read("depth", source.size.depth);

    const bool hasValues = fields.push("values");
    if (hasValues) {
        lua::core::FloatBufferBinding::readNumbers(L, -1, "values", std::get<std::vector<float>>(source.values));
        lua_pop(L, 1);
    }

    const bool hasBytes = fields.push("bytes");
    if (hasValues == hasBytes) {
        throw std::invalid_argument("A volume needs either its \"values\", a list or a float buffer with one number for each cell, or its \"bytes\", a string or a data view with one byte for each cell.");
    }

    if (hasBytes) {
        const std::string_view bytes = lua::ValueCheck::inField("bytes", [L] { return lua::TypeConverter::readBytes(L, -1); });
        source.values = std::vector<std::uint8_t>(bytes.begin(), bytes.end());
        lua_pop(L, 1);
    }

    return source;
}

std::shared_ptr<haylen::graphics3d::VolumeData3D> VolumeData3DBinding::make(const Source& source) {
    if (const auto* bytes = std::get_if<std::vector<std::uint8_t>>(&source.values)) {
        return VolumeData3D::fromBytes(source.size, *bytes);
    }

    return VolumeData3D::fromValues(source.size, std::get<std::vector<float>>(source.values));
}

int VolumeData3DBinding::create(lua_State* L) {
    push(L, make(readSource(L)));
    return 1;
}

// The values copy on the frame thread, since a script may change its buffer, and a worker gathers the blocks.
int VolumeData3DBinding::createAsync(lua_State* L) {
    return lua::AsyncJob::run(L, 2, "graphics3d.newVolumeDataAsync", [source = readSource(L)] { return make(source); }, &push);
}

void VolumeData3DBinding::push(lua_State* L, const std::shared_ptr<VolumeData3D>& data) {
    lua::Stack::push(L, data);
}

int VolumeData3DBinding::update(lua_State* L) {
    VolumeData3D& data = lua::Userdata::check<VolumeData3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kRegionFields});
    VolumeData3D::Region region;
    fields.read("x", region.x);
    fields.read("y", region.y);
    fields.read("z", region.z);

    const VolumeData3D::Size size = data.getSize();
    region.size = {.width = getRest(region.x, size.width), .height = getRest(region.y, size.height), .depth = getRest(region.z, size.depth)};
    fields.read("width", region.size.width);
    fields.read("height", region.size.height);
    fields.read("depth", region.size.depth);
    if (!fields.push("values")) {
        throw std::invalid_argument("The function \"data:update\" needs the new \"values\", a list or a float buffer with one number for each cell of the box.");
    }

    // A float buffer is read in place, so a simulation that writes its values in every frame copies them once.
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, -1)) {
        data.update(region, buffer->getValues());
        return 0;
    }

    std::vector<float> values;
    lua::core::FloatBufferBinding::readNumbers(L, -1, "values", values);
    data.update(region, values);
    return 0;
}

int VolumeData3DBinding::getRest(int first, int side) noexcept {
    return first >= 0 && first < side ? side - first : side;
}

int VolumeData3DBinding::sample(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).sample(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int VolumeData3DBinding::getWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).getSize().width);
    return 1;
}

int VolumeData3DBinding::getHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).getSize().height);
    return 1;
}

int VolumeData3DBinding::getDepth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).getSize().depth);
    return 1;
}

int VolumeData3DBinding::getFormat(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).getFormat());
    return 1;
}

int VolumeData3DBinding::getRange(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VolumeData3D>(L, 1).getRange());
    return 1;
}

void VolumeData3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VolumeData3D> builder(L);
    builder.function("update", &lua::Binding::native<&update>).function("sample", &lua::Binding::native<&sample>);
    builder.property("width", &lua::Binding::native<&getWidth>).property("height", &lua::Binding::native<&getHeight>).property("depth", &lua::Binding::native<&getDepth>);
    builder.property("format", &lua::Binding::native<&getFormat>).property("range", &lua::Binding::native<&getRange>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<VolumeData3D>>).install();
}

} // namespace haylen::lua::graphics3d
