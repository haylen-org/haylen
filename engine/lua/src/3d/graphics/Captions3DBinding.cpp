#include "3d/graphics/Captions3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <optional>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Captions3D;

int Captions3DBinding::addCaptions(lua_State* L) {
    Captions3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields});
    if (fields) {
        fields->read("placement", options.placement);
        fields->read("point", options.point);
        fields->read("distance", options.distance);
        fields->read("elevation", options.elevation);
        fields->read("width", options.width);
        fields->read("slack", options.slack);
        fields->read("followTime", options.followTime);
        fields->read("depthTest", options.depthTest);
        fields->read("layers", options.layers);
        fields->read("visible", options.visible);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const int results = Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createCaptions(options, lifetime));
    lua::Owners::hold(L, owner);
    return results;
}

// Shows a caption with `captions:show(text[, {speaker, duration}])` and returns its number, which `captions:remove` takes.
int Captions3DBinding::show(lua_State* L) {
    Captions3D& captions = lua::Userdata::check<Captions3D>(L, 1);
    Captions3D::Caption caption{.text = lua::Stack::read<haylen::core::Json>(L, 2)};
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kCaptionFields})) {
        fields->read("speaker", caption.speaker);
        fields->read("duration", caption.duration);
    }

    lua::Stack::push(L, captions.show(caption));
    return 1;
}

int Captions3DBinding::remove(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Captions3D>(L, 1).remove(lua::Stack::read<std::uint64_t>(L, 2)));
    return 1;
}

int Captions3DBinding::clear(lua_State* L) {
    lua::Userdata::check<Captions3D>(L, 1).clear();
    return 0;
}

int Captions3DBinding::count(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Captions3D>(L, 1).getCount());
    return 1;
}

void Captions3DBinding::install(lua_State* L) {
    using Options = Captions3D::Options;
    lua::ClassBuilder<Captions3D> builder(L);
    Billboard3DBinding::addOption<Captions3D, &Options::placement>(builder, "placement");
    Billboard3DBinding::addOption<Captions3D, &Options::point>(builder, "point");
    Billboard3DBinding::addOption<Captions3D, &Options::distance>(builder, "distance");
    Billboard3DBinding::addOption<Captions3D, &Options::elevation>(builder, "elevation");
    Billboard3DBinding::addOption<Captions3D, &Options::width>(builder, "width");
    Billboard3DBinding::addOption<Captions3D, &Options::slack>(builder, "slack");
    Billboard3DBinding::addOption<Captions3D, &Options::followTime>(builder, "followTime");
    Billboard3DBinding::addOption<Captions3D, &Options::depthTest>(builder, "depthTest");
    Billboard3DBinding::addOption<Captions3D, &Options::layers>(builder, "layers");
    Billboard3DBinding::addOption<Captions3D, &Options::visible>(builder, "visible");
    ClipGroup3DBinding::addProperty(builder);
    Billboard3DBinding::addValid(builder);
    // clang-format off
    builder.property("count", &lua::Binding::native<&count>)
        .function("show", &lua::Binding::native<&show>)
        .function("remove", &lua::Binding::native<&remove>)
        .function("clear", &lua::Binding::native<&clear>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Captions3D>>)
        .install();
    // clang-format on
    lua::RenderParts3D::add<Captions3D>(L);
}

} // namespace haylen::lua::graphics3d
