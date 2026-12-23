#include "3d/graphics/GuiPanel3DBinding.hpp"

#include <lua.hpp>

#include <optional>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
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
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "runtime/Owners.hpp"
#include "ui/SurfaceBinding.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::GuiPanel3D;

int GuiPanel3DBinding::addGuiPanel(lua_State* L) {
    GuiPanel3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields, kOwnerFields});
    if (fields) {
        fields->read("size", options.size);
        fields->read("unitsPerMeter", options.unitsPerMeter);
        fields->read("curveRadius", options.curveRadius);
        fields->read("resolution", options.resolution);
        fields->read("maxSide", options.maxSide);
        fields->read("clearColor", options.clearColor);
        fields->read("color", options.color);
        fields->read("interactive", options.interactive);
        fields->read("focusOnPress", options.focusOnPress);
        fields->read("decorative", options.decorative);
        fields->read("depthTest", options.depthTest);
        fields->read("lit", options.lit);
        fields->read("toneMapped", options.toneMapped);
        fields->read("fog", options.fog);
        fields->read("renderOrder", options.renderOrder);
        fields->read("layers", options.layers);
        fields->read("castsShadows", options.castsShadows);
        fields->read("receivesShadows", options.receivesShadows);
        fields->read("visible", options.visible);
        fields->read("transform", options.transform);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const int results = Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createGuiPanel(options, lifetime));
    lua::Owners::hold(L, owner);
    return results;
}

int GuiPanel3DBinding::guiPanel(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Userdata::emplace<GuiPanel3D>(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getGuiPanel(component));
    return 1;
}

int GuiPanel3DBinding::surface(lua_State* L) {
    lua::Userdata::emplace<haylen::ui::Surface>(L, lua::Userdata::check<GuiPanel3D>(L, 1).getSurface());
    return 1;
}

int GuiPanel3DBinding::layer(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GuiPanel3D>(L, 1).isLayer());
    return 1;
}

int GuiPanel3DBinding::worldPoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GuiPanel3D>(L, 1).getWorldPoint(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int GuiPanel3DBinding::findPoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GuiPanel3D>(L, 1).findPoint(lua::Stack::read<haylen::math::Ray3D>(L, 2)));
    return 1;
}

int GuiPanel3DBinding::screenPoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GuiPanel3D>(L, 1).getScreenPoint(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int GuiPanel3DBinding::updateLayer(lua_State* L) {
    GuiPanel3D& panel = lua::Userdata::check<GuiPanel3D>(L, 1);
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 2);
    lua::Stack::push(L, panel.updateLayer(session, lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 3)));
    return 1;
}

int GuiPanel3DBinding::removeLayer(lua_State* L) {
    lua::Userdata::check<GuiPanel3D>(L, 1).removeLayer();
    return 0;
}

void GuiPanel3DBinding::install(lua_State* L) {
    using Options = GuiPanel3D::Options;
    lua::ClassBuilder<GuiPanel3D> builder(L);
    Billboard3DBinding::addOption<GuiPanel3D, &Options::size>(builder, "size");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::unitsPerMeter>(builder, "unitsPerMeter");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::curveRadius>(builder, "curveRadius");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::resolution>(builder, "resolution");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::maxSide>(builder, "maxSide");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::clearColor>(builder, "clearColor");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::color>(builder, "color");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::interactive>(builder, "interactive");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::focusOnPress>(builder, "focusOnPress");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::decorative>(builder, "decorative");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::depthTest>(builder, "depthTest");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::lit>(builder, "lit");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::toneMapped>(builder, "toneMapped");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::fog>(builder, "fog");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::renderOrder>(builder, "renderOrder");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::layers>(builder, "layers");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::castsShadows>(builder, "castsShadows");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::receivesShadows>(builder, "receivesShadows");
    Billboard3DBinding::addOption<GuiPanel3D, &Options::visible>(builder, "visible");
    Billboard3DBinding::addTransform(builder);
    ClipGroup3DBinding::addProperty(builder);
    Billboard3DBinding::addValid(builder);
    // clang-format off
    builder.property("surface", &lua::Binding::native<&surface>)
        .property("layer", &lua::Binding::native<&layer>)
        .function("worldPoint", &lua::Binding::native<&worldPoint>)
        .function("findPoint", &lua::Binding::native<&findPoint>)
        .function("screenPoint", &lua::Binding::native<&screenPoint>)
        .function("updateLayer", &lua::Binding::native<&updateLayer>)
        .function("removeLayer", &lua::Binding::native<&removeLayer>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<GuiPanel3D>>)
        .install();
    // clang-format on
    lua::RenderParts3D::add<GuiPanel3D>(L);
}

} // namespace haylen::lua::graphics3d
