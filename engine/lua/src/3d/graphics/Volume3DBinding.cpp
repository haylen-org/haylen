#include "3d/graphics/Volume3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "3d/graphics/VolumeData3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::VolumeData3D;

std::vector<haylen::graphics3d::Volume3D::TransferPoint> Volume3DBinding::readTransfer(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    std::vector<Volume3D::TransferPoint> points;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    points.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        // clang-format off
        points.push_back(lua::ValueCheck::inItem(static_cast<std::size_t>(item), [L] {
            const lua::Options fields(L, -1, {kPointFields});
            Volume3D::TransferPoint point;
            fields.read("value", point.value);
            fields.read("color", point.color);
            return point;
        }));
        // clang-format on
        lua_pop(L, 1);
    }

    return points;
}

haylen::graphics3d::Volume3D::Noise Volume3DBinding::readNoise(lua_State* L, int index) {
    const lua::Options fields(L, index, {kNoiseFields});
    Volume3D::Noise noise;
    fields.read("amount", noise.amount);
    fields.read("frequency", noise.frequency);
    fields.read("speed", noise.speed);
    fields.read("octaves", noise.octaves);
    fields.read("gain", noise.gain);
    fields.read("seed", noise.seed);
    return noise;
}

int Volume3DBinding::addVolume(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});
    Volume3D::Options options;
    if (!fields.push("data")) {
        throw std::invalid_argument("A volume needs its values in \"data\", which \"graphics3d.newVolumeData\" makes and the asset type \"volume3d\" loads.");
    }

    options.data = lua::ValueCheck::inField("data", [L] { return lua::Userdata::checkShared<VolumeData3D>(L, -1); });
    lua_pop(L, 1);
    if (fields.push("transfer")) {
        options.transfer = lua::ValueCheck::inField("transfer", [L] { return readTransfer(L, -1); });
        lua_pop(L, 1);
    }

    if (fields.push("noise")) {
        options.noise = lua::ValueCheck::inField("noise", [L] { return readNoise(L, -1); });
        lua_pop(L, 1);
    }

    fields.read("size", options.size);
    fields.read("window", options.window);
    fields.read("density", options.density);
    fields.read("color", options.color);
    fields.read("emission", options.emission);
    fields.read("crop", options.crop);
    fields.read("stepSize", options.stepSize);
    fields.read("maxSteps", options.maxSteps);
    fields.read("lit", options.lit);
    fields.read("toneMapped", options.toneMapped);
    fields.read("fog", options.fog);
    fields.read("renderOrder", options.renderOrder);
    fields.read("layers", options.layers);
    fields.read("receivesShadows", options.receivesShadows);
    fields.read("visible", options.visible);
    fields.read("pickable", options.pickable);
    fields.read("transform", options.transform);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().createVolume(std::move(options)));
}

int Volume3DBinding::setComponentData(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().setVolumeData(component, lua::Userdata::checkShared<VolumeData3D>(L, 2));
    return 0;
}

int Volume3DBinding::getData(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Volume3D>(L, 1).getOptions().data);
    return 1;
}

int Volume3DBinding::setData(lua_State* L) {
    Volume3D& volume = lua::Userdata::check<Volume3D>(L, 1);
    Volume3D::Options options = volume.getOptions();
    options.data = lua::Userdata::checkShared<VolumeData3D>(L, 3);
    volume.setOptions(std::move(options));
    return 0;
}

// The size reads as the sides that the volume shows, also where the shape of its values gives them.
int Volume3DBinding::getSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Volume3D>(L, 1).getSize());
    return 1;
}

int Volume3DBinding::setSize(lua_State* L) {
    Volume3D& volume = lua::Userdata::check<Volume3D>(L, 1);
    Volume3D::Options options = volume.getOptions();
    options.size = lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 3);
    volume.setOptions(std::move(options));
    return 0;
}

int Volume3DBinding::getTransfer(lua_State* L) {
    const std::vector<Volume3D::TransferPoint>& points = lua::Userdata::check<Volume3D>(L, 1).getOptions().transfer;
    lua_createtable(L, static_cast<int>(points.size()), 0);
    for (std::size_t index = 0; index < points.size(); ++index) {
        lua_createtable(L, 0, static_cast<int>(kPointFields.size()));
        lua::Stack::push(L, points[index].value);
        lua_setfield(L, -2, "value");
        lua::Stack::push(L, points[index].color);
        lua_setfield(L, -2, "color");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Volume3DBinding::setTransfer(lua_State* L) {
    lua::Userdata::check<Volume3D>(L, 1).setTransfer(readTransfer(L, 3));
    return 0;
}

int Volume3DBinding::getWindow(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Volume3D>(L, 1).getOptions().window);
    return 1;
}

int Volume3DBinding::setWindow(lua_State* L) {
    lua::Userdata::check<Volume3D>(L, 1).setWindow(lua::Stack::read<haylen::math::FloatRange>(L, 3));
    return 0;
}

int Volume3DBinding::getDensity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Volume3D>(L, 1).getOptions().density);
    return 1;
}

int Volume3DBinding::setDensity(lua_State* L) {
    lua::Userdata::check<Volume3D>(L, 1).setDensity(lua::Stack::read<float>(L, 3));
    return 0;
}

int Volume3DBinding::getCrop(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Volume3D>(L, 1).getOptions().crop);
    return 1;
}

int Volume3DBinding::setCrop(lua_State* L) {
    lua::Userdata::check<Volume3D>(L, 1).setCrop(lua::Stack::read<haylen::math::Box3D>(L, 3));
    return 0;
}

int Volume3DBinding::getNoise(lua_State* L) {
    const Volume3D::Noise& noise = lua::Userdata::check<Volume3D>(L, 1).getOptions().noise;
    lua_createtable(L, 0, static_cast<int>(kNoiseFields.size()));
    lua::Stack::push(L, noise.amount);
    lua_setfield(L, -2, "amount");
    lua::Stack::push(L, noise.frequency);
    lua_setfield(L, -2, "frequency");
    lua::Stack::push(L, noise.speed);
    lua_setfield(L, -2, "speed");
    lua::Stack::push(L, noise.octaves);
    lua_setfield(L, -2, "octaves");
    lua::Stack::push(L, noise.gain);
    lua_setfield(L, -2, "gain");
    lua::Stack::push(L, noise.seed);
    lua_setfield(L, -2, "seed");
    return 1;
}

int Volume3DBinding::setNoise(lua_State* L) {
    Volume3D& volume = lua::Userdata::check<Volume3D>(L, 1);
    Volume3D::Options options = volume.getOptions();
    options.noise = readNoise(L, 3);
    volume.setOptions(std::move(options));
    return 0;
}

int Volume3DBinding::support(lua_State* L) {
    static_cast<void>(lua::Userdata::check<Volume3D>(L, 1));
    const auto& names = haylen::core::EnumNames<Volume3D::Feature>::kNames;
    lua_createtable(L, 0, static_cast<int>(names.size()));
    for (const auto& [name, feature] : names) {
        lua::Stack::push(L, name);
        ViewEffect3DBinding::pushSupport(L, Volume3D::getSupport(feature));
        lua_rawset(L, -3);
    }

    return 1;
}

void Volume3DBinding::install(lua_State* L) {
    using Options = Volume3D::Options;
    lua::ClassBuilder<Volume3D> builder(L);
    builder.property("data", &lua::Binding::native<&getData>, &lua::Binding::native<&setData>);
    builder.property("size", &lua::Binding::native<&getSize>, &lua::Binding::native<&setSize>);
    builder.property("transfer", &lua::Binding::native<&getTransfer>, &lua::Binding::native<&setTransfer>);
    builder.property("window", &lua::Binding::native<&getWindow>, &lua::Binding::native<&setWindow>);
    builder.property("density", &lua::Binding::native<&getDensity>, &lua::Binding::native<&setDensity>);
    builder.property("crop", &lua::Binding::native<&getCrop>, &lua::Binding::native<&setCrop>);
    builder.property("noise", &lua::Binding::native<&getNoise>, &lua::Binding::native<&setNoise>);
    Billboard3DBinding::addOption<Volume3D, &Options::emission>(builder, "emission");
    Billboard3DBinding::addOption<Volume3D, &Options::stepSize>(builder, "stepSize");
    Billboard3DBinding::addOption<Volume3D, &Options::maxSteps>(builder, "maxSteps");
    Billboard3DBinding::addOption<Volume3D, &Options::lit>(builder, "lit");
    Billboard3DBinding::addOption<Volume3D, &Options::toneMapped>(builder, "toneMapped");
    Billboard3DBinding::addOption<Volume3D, &Options::fog>(builder, "fog");
    Billboard3DBinding::addOption<Volume3D, &Options::renderOrder>(builder, "renderOrder");
    Billboard3DBinding::addOption<Volume3D, &Options::layers>(builder, "layers");
    Billboard3DBinding::addOption<Volume3D, &Options::receivesShadows>(builder, "receivesShadows");
    Billboard3DBinding::addOption<Volume3D, &Options::visible>(builder, "visible");
    Billboard3DBinding::addOption<Volume3D, &Options::pickable>(builder, "pickable");
    Billboard3DBinding::addColor(builder);
    Billboard3DBinding::addTransform(builder);
    ClipGroup3DBinding::addProperty(builder);
    Billboard3DBinding::addValid(builder);
    builder.function("support", &lua::Binding::native<&support>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Volume3D>>).install();
    lua::RenderParts3D::add<Volume3D>(L);
}

} // namespace haylen::lua::graphics3d
