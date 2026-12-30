#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::graphics3d {

// What the bindings of `Lines3D`, `Points3D` and `PointCloud3D` share: the properties and options of their `DrawOptions3D`, and the lists of their data, which are tables or float buffers.
class Strokes3DBinding final {
  public:
    static constexpr std::array<std::string_view, 11> kDrawFields{"screenSize", "depthTest", "lit", "toneMapped", "fog", "renderOrder", "layers", "castsShadows", "receivesShadows", "visible", "pickable"};

    static void readDraw(const lua::Options& fields, haylen::graphics3d::DrawOptions3D& draw);

    // Add the properties of the draw options, `color`, `transform` and `valid`, and for lines and points also `pointCount`.
    template <typename Part> static void addDrawProperties(lua::ClassBuilder<Part>& builder);
    template <typename Part> static void addProperties(lua::ClassBuilder<Part>& builder);

    // How many entries of each float buffer the data takes, which the option `count` gives, or nothing for all of them.
    [[nodiscard]] static std::optional<std::size_t> readCount(lua_State* L, const lua::Options& fields);

    // Raises for an option of the data in a table that names other lines or points in `data`, whose data comes whole. The text `kind` names what the table makes, `Lines3D` or `Points3D`.
    static void refuseData(lua_State* L, const lua::Options& fields, lua::Table::FieldNames names, std::string_view kind);

    // Read a list of the data, whose storage the next call reuses: a table of values, or a float buffer with three numbers for each point, four for each color or one for each number, one entry after another. A list that the options lack comes out empty.
    static void readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<haylen::math::Vec3>& into);
    static void readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<haylen::math::Color>& into);
    static void readList(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<float>& into);

  private:
    // Reads a list whose entries take `Numbers` floats of a buffer, which `make` turns into one.
    template <std::size_t Numbers, typename Value, typename Make> static void readEntries(lua_State* L, const lua::Options& fields, const char* name, std::optional<std::size_t> count, std::vector<Value>& into, Make make);
    template <typename Part> static int getPointCount(lua_State* L);
};

template <typename Part> int Strokes3DBinding::getPointCount(lua_State* L) {
    const auto& data = lua::Userdata::check<Part>(L, 1).getOptions().data;
    lua::Stack::push(L, data ? data->points.size() : std::size_t{0});
    return 1;
}

template <typename Part> void Strokes3DBinding::addDrawProperties(lua::ClassBuilder<Part>& builder) {
    using haylen::graphics3d::DrawOptions3D;
    constexpr auto kDraw = &Part::Options::draw;
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::screenSize>(builder, "screenSize");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::depthTest>(builder, "depthTest");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::lit>(builder, "lit");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::toneMapped>(builder, "toneMapped");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::fog>(builder, "fog");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::renderOrder>(builder, "renderOrder");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::layers>(builder, "layers");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::castsShadows>(builder, "castsShadows");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::receivesShadows>(builder, "receivesShadows");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::visible>(builder, "visible");
    Billboard3DBinding::addNested<Part, kDraw, &DrawOptions3D::pickable>(builder, "pickable");
    Billboard3DBinding::addColor(builder);
    Billboard3DBinding::addTransform(builder);
    ClipGroup3DBinding::addProperty(builder);
    Billboard3DBinding::addValid(builder);
}

template <typename Part> void Strokes3DBinding::addProperties(lua::ClassBuilder<Part>& builder) {
    addDrawProperties(builder);
    builder.property("pointCount", &lua::Binding::native<&getPointCount<Part>>);
}

} // namespace haylen::lua::graphics3d
