#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::lua::graphics3d {

// What the bindings of the parts of a render world share, `Part` being the class of the part, such as `Sprite3D`: the properties of their options, the options of the `Billboard3D` of a sprite and a text, and how a part joins and leaves its world.
class Billboard3DBinding final {
  public:
    static constexpr std::array<std::string_view, 11> kFields{"billboard", "screenSize", "pixelsPerMeter", "depthTest", "lit", "toneMapped", "renderOrder", "layers", "castsShadows", "visible", "pickable"};

    static void read(const lua::Options& fields, haylen::graphics3d::Billboard3D& billboard);

    // Adds the properties of the billboard, `color`, `transform`, `worldSize` and `valid`.
    template <typename Part> static void addProperties(lua::ClassBuilder<Part>& builder);

    // Adds a property of a field of the options, where the other fields keep their values and a new one takes the checks of the part.
    template <typename Part, auto Field> static void addOption(lua::ClassBuilder<Part>& builder, const char* name);

    // Adds a property of a field of a group of the options, such as their `Billboard3D`, as `addOption` does.
    template <typename Part, auto Group, auto Field> static void addNested(lua::ClassBuilder<Part>& builder, const char* name);

    // Adds `color`, and `transform` and `valid`, whether the part is in a world.
    template <typename Part> static void addColor(lua::ClassBuilder<Part>& builder);
    template <typename Part> static void addTransform(lua::ClassBuilder<Part>& builder);
    template <typename Part> static void addValid(lua::ClassBuilder<Part>& builder);

    // Hands the part to the world at index 1 and leaves its userdata, which keeps the world alive, on the stack.
    template <typename Part> static int add(lua_State* L, std::shared_ptr<Part> part);

    // Takes the part at index 2 out of the world at index 1 and returns whether the value there is such a part. Throws `std::invalid_argument` for a part of another world.
    template <typename Part> [[nodiscard]] static bool remove(lua_State* L);

    // Whether the value at index 2 is such a part that the world at index 1 holds.
    template <typename Part> [[nodiscard]] static bool contains(lua_State* L);

  private:
    template <typename Part, auto Field> static int getOption(lua_State* L);
    template <typename Part, auto Field> static int setOption(lua_State* L);
    template <typename Part, auto Group, auto Field> static int getNested(lua_State* L);
    template <typename Part, auto Group, auto Field> static int setNested(lua_State* L);
    template <typename Part> static int getColor(lua_State* L);
    template <typename Part> static int setColor(lua_State* L);
    template <typename Part> static int getTransform(lua_State* L);
    template <typename Part> static int setTransform(lua_State* L);
    template <typename Part> static int getWorldSize(lua_State* L);
    template <typename Part> static int getValid(lua_State* L);
};

template <typename Part, auto Field> int Billboard3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).getOptions().*Field);
    return 1;
}

template <typename Part, auto Field> int Billboard3DBinding::setOption(lua_State* L) {
    Part& part = lua::Userdata::check<Part>(L, 1);
    typename Part::Options options = part.getOptions();
    options.*Field = lua::Stack::read<std::remove_cvref_t<decltype(options.*Field)>>(L, 3);
    part.setOptions(std::move(options));
    return 0;
}

template <typename Part, auto Field> void Billboard3DBinding::addOption(lua::ClassBuilder<Part>& builder, const char* name) {
    builder.property(name, &lua::Binding::native<&getOption<Part, Field>>, &lua::Binding::native<&setOption<Part, Field>>);
}

template <typename Part, auto Group, auto Field> int Billboard3DBinding::getNested(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).getOptions().*Group.*Field);
    return 1;
}

template <typename Part, auto Group, auto Field> int Billboard3DBinding::setNested(lua_State* L) {
    Part& part = lua::Userdata::check<Part>(L, 1);
    typename Part::Options options = part.getOptions();
    options.*Group.*Field = lua::Stack::read<std::remove_cvref_t<decltype(options.*Group.*Field)>>(L, 3);
    part.setOptions(std::move(options));
    return 0;
}

template <typename Part, auto Group, auto Field> void Billboard3DBinding::addNested(lua::ClassBuilder<Part>& builder, const char* name) {
    builder.property(name, &lua::Binding::native<&getNested<Part, Group, Field>>, &lua::Binding::native<&setNested<Part, Group, Field>>);
}

template <typename Part> int Billboard3DBinding::getColor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).getOptions().color);
    return 1;
}

template <typename Part> int Billboard3DBinding::setColor(lua_State* L) {
    lua::Userdata::check<Part>(L, 1).setColor(lua::Stack::read<haylen::math::Color>(L, 3));
    return 0;
}

template <typename Part> int Billboard3DBinding::getTransform(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).getOptions().transform);
    return 1;
}

template <typename Part> int Billboard3DBinding::setTransform(lua_State* L) {
    lua::Userdata::check<Part>(L, 1).setTransform(lua::Stack::read<haylen::math::Mat4>(L, 3));
    return 0;
}

template <typename Part> int Billboard3DBinding::getWorldSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).getSize());
    return 1;
}

template <typename Part> int Billboard3DBinding::getValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Part>(L, 1).isInWorld());
    return 1;
}

template <typename Part> void Billboard3DBinding::addColor(lua::ClassBuilder<Part>& builder) {
    builder.property("color", &lua::Binding::native<&getColor<Part>>, &lua::Binding::native<&setColor<Part>>);
}

template <typename Part> void Billboard3DBinding::addTransform(lua::ClassBuilder<Part>& builder) {
    builder.property("transform", &lua::Binding::native<&getTransform<Part>>, &lua::Binding::native<&setTransform<Part>>);
}

template <typename Part> void Billboard3DBinding::addValid(lua::ClassBuilder<Part>& builder) {
    builder.property("valid", &lua::Binding::native<&getValid<Part>>);
}

template <typename Part> void Billboard3DBinding::addProperties(lua::ClassBuilder<Part>& builder) {
    using haylen::graphics3d::Billboard3D;
    addNested<Part, &Part::Options::billboard, &Billboard3D::mode>(builder, "billboard");
    addNested<Part, &Part::Options::billboard, &Billboard3D::screenSize>(builder, "screenSize");
    addNested<Part, &Part::Options::billboard, &Billboard3D::pixelsPerMeter>(builder, "pixelsPerMeter");
    addNested<Part, &Part::Options::billboard, &Billboard3D::depthTest>(builder, "depthTest");
    addNested<Part, &Part::Options::billboard, &Billboard3D::lit>(builder, "lit");
    addNested<Part, &Part::Options::billboard, &Billboard3D::toneMapped>(builder, "toneMapped");
    addNested<Part, &Part::Options::billboard, &Billboard3D::renderOrder>(builder, "renderOrder");
    addNested<Part, &Part::Options::billboard, &Billboard3D::layers>(builder, "layers");
    addNested<Part, &Part::Options::billboard, &Billboard3D::castsShadows>(builder, "castsShadows");
    addNested<Part, &Part::Options::billboard, &Billboard3D::visible>(builder, "visible");
    addNested<Part, &Part::Options::billboard, &Billboard3D::pickable>(builder, "pickable");
    addColor(builder);
    builder.property("worldSize", &lua::Binding::native<&getWorldSize<Part>>);
    addTransform(builder);
    addValid(builder);
}

template <typename Part> int Billboard3DBinding::add(lua_State* L, std::shared_ptr<Part> part) {
    lua::Userdata::check<haylen::graphics3d::RenderWorld3D>(L, 1).addPart(part);
    lua::Userdata::emplace<Part>(L, std::move(part));
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

template <typename Part> bool Billboard3DBinding::contains(lua_State* L) {
    const Part* part = lua::Userdata::test<Part>(L, 2);
    if (part == nullptr) {
        return false;
    }

    lua::Userdata::pushField(L, 2, "world");
    const bool own = lua_rawequal(L, -1, 1) != 0;
    lua_pop(L, 1);
    return own && part->isInWorld();
}

template <typename Part> bool Billboard3DBinding::remove(lua_State* L) {
    const Part* part = lua::Userdata::test<Part>(L, 2);
    if (part == nullptr) {
        return false;
    }

    if (part->isInWorld() && !contains<Part>(L)) {
        throw std::invalid_argument("This part belongs to another render world. Remove it from the world that you added it to.");
    }

    lua::Userdata::check<haylen::graphics3d::RenderWorld3D>(L, 1).removePart(*part);
    return true;
}

} // namespace haylen::lua::graphics3d
