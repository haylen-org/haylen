#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Options.hpp"

#include <array>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua {

void TypeConverter::pushComponent(lua_State* L, int table, const char* name, lua_Integer position) {
    if (lua_getfield(L, table, name) == LUA_TNIL) {
        lua_pop(L, 1);
        lua_rawgeti(L, table, position);
    }
}

float TypeConverter::numberComponent(lua_State* L, int table, const char* name, lua_Integer position, std::optional<float> fallback) {
    pushComponent(L, table, name, position);
    if (lua_isnil(L, -1) && fallback) {
        lua_pop(L, 1);
        return *fallback;
    }

    return Converter<float>::fromNumber(popNumber(L, name));
}

double TypeConverter::preciseComponent(lua_State* L, int table, const char* name, lua_Integer position) {
    pushComponent(L, table, name, position);
    return popNumber(L, name);
}

lua_Number TypeConverter::popNumber(lua_State* L, const char* name) {
    if (lua_type(L, -1) != LUA_TNUMBER) {
        throw std::runtime_error(std::format("Expected a number in field \"{}\".", name));
    }

    const lua_Number value = lua_tonumber(L, -1);
    lua_pop(L, 1);
    return value;
}

haylen::math::Vec2 TypeConverter::pointComponent(lua_State* L, int table, const char* name, lua_Integer position) {
    pushComponent(L, table, name, position);
    if (!Stack::is<haylen::math::Vec2>(L, -1)) {
        throw std::runtime_error(std::format("Expected a point in field \"{}\".", name));
    }

    const haylen::math::Vec2 value = Stack::read<haylen::math::Vec2>(L, -1);
    lua_pop(L, 1);
    return value;
}

haylen::math::Vec2 Converter<haylen::math::Vec2>::read(lua_State* L, int index) {
    if (const haylen::math::Vec2* value = Userdata::test<haylen::math::Vec2>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Vec2 or table with x and y");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2)};
}

bool Converter<haylen::math::Vec2>::is(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return Userdata::test<haylen::math::Vec2>(L, index) != nullptr;
    }

    TypeConverter::pushComponent(L, lua_absindex(L, index), "z", 3);
    const bool flat = lua_isnil(L, -1);
    lua_pop(L, 1);
    return flat;
}

haylen::math::Vec3 Converter<haylen::math::Vec3>::read(lua_State* L, int index) {
    if (const haylen::math::Vec3* value = Userdata::test<haylen::math::Vec3>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Vec3 or table with x, y and z");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3)};
}

bool Converter<haylen::math::Vec3>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Vec3>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::DVec3 Converter<haylen::math::DVec3>::read(lua_State* L, int index) {
    if (const haylen::math::DVec3* value = Userdata::test<haylen::math::DVec3>(L, index)) {
        return *value;
    }

    if (const haylen::math::Vec3* value = Userdata::test<haylen::math::Vec3>(L, index)) {
        return haylen::math::DVec3::fromVec3(*value);
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "DVec3, Vec3 or table with x, y and z");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::preciseComponent(L, table, "x", 1), TypeConverter::preciseComponent(L, table, "y", 2), TypeConverter::preciseComponent(L, table, "z", 3)};
}

bool Converter<haylen::math::DVec3>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::DVec3>(L, index) != nullptr || Converter<haylen::math::Vec3>::is(L, index);
}

haylen::math::Vec4 Converter<haylen::math::Vec4>::read(lua_State* L, int index) {
    if (const haylen::math::Vec4* value = Userdata::test<haylen::math::Vec4>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Vec4 or table with x, y, z and w");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3), TypeConverter::numberComponent(L, table, "w", 4)};
}

bool Converter<haylen::math::Vec4>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Vec4>(L, index) != nullptr || lua_istable(L, index);
}

void TypeConverter::readMatrixValues(lua_State* L, int index, std::span<float> values, const char* expected) {
    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, expected);
    }

    const int table = lua_absindex(L, index);
    if (lua_rawlen(L, table) != values.size()) {
        throw std::runtime_error(std::format("A matrix table lists its {} numbers by columns, and this one holds {} values.", values.size(), lua_rawlen(L, table)));
    }

    for (std::size_t place = 0; place < values.size(); ++place) {
        if (lua_rawgeti(L, table, static_cast<lua_Integer>(place + 1)) != LUA_TNUMBER) {
            throw std::runtime_error(std::format("The value {} of a matrix table must be a number.", place + 1));
        }

        values[place] = Converter<float>::fromNumber(lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
}

haylen::math::Mat3 Converter<haylen::math::Mat3>::read(lua_State* L, int index) {
    if (const haylen::math::Mat3* value = Userdata::test<haylen::math::Mat3>(L, index)) {
        return *value;
    }

    haylen::math::Mat3 matrix;
    TypeConverter::readMatrixValues(L, index, matrix.values, "Mat3 or table of 9 numbers");
    return matrix;
}

bool Converter<haylen::math::Mat3>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Mat3>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Mat4 Converter<haylen::math::Mat4>::read(lua_State* L, int index) {
    if (const haylen::math::Mat4* value = Userdata::test<haylen::math::Mat4>(L, index)) {
        return *value;
    }

    haylen::math::Mat4 matrix;
    TypeConverter::readMatrixValues(L, index, matrix.values, "Mat4 or table of 16 numbers");
    return matrix;
}

bool Converter<haylen::math::Mat4>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Mat4>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Quat Converter<haylen::math::Quat>::read(lua_State* L, int index) {
    if (const haylen::math::Quat* value = Userdata::test<haylen::math::Quat>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Quat or table with x, y, z and w");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3), TypeConverter::numberComponent(L, table, "w", 4)};
}

bool Converter<haylen::math::Quat>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Quat>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Plane3D Converter<haylen::math::Plane3D>::read(lua_State* L, int index) {
    if (const haylen::math::Plane3D* value = Userdata::test<haylen::math::Plane3D>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Plane or table with normal and distance");
    }

    const int table = lua_absindex(L, index);
    TypeConverter::pushComponent(L, table, "normal", 1);
    const haylen::math::Vec3 normal = Stack::read<haylen::math::Vec3>(L, -1);
    lua_pop(L, 1);
    return haylen::math::Plane3D::fromNormal(normal, TypeConverter::numberComponent(L, table, "distance", 2));
}

haylen::math::Rect2D Converter<haylen::math::Rect2D>::read(lua_State* L, int index) {
    if (const haylen::math::Rect2D* value = Userdata::test<haylen::math::Rect2D>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Rect or table with x, y, width and height");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "width", 3), TypeConverter::numberComponent(L, table, "height", 4)};
}

bool Converter<haylen::math::Rect2D>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Rect2D>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Color Converter<haylen::math::Color>::read(lua_State* L, int index) {
    if (const haylen::math::Color* value = Userdata::test<haylen::math::Color>(L, index)) {
        return *value;
    }

    if (lua_type(L, index) == LUA_TSTRING) {
        const std::optional<haylen::math::Color> parsed = haylen::math::Color::parse(lua_tostring(L, index));
        if (!parsed) {
            ValueCheck::fail(L, index, "invalid color text, expected #RRGGBB or #AARRGGBB");
        }

        return *parsed;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Color, color text or table with r, g and b");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "r", 1), TypeConverter::numberComponent(L, table, "g", 2), TypeConverter::numberComponent(L, table, "b", 3), TypeConverter::numberComponent(L, table, "a", 4, 1.0F)};
}

bool Converter<haylen::math::Color>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Color>(L, index) != nullptr || lua_type(L, index) == LUA_TSTRING || lua_istable(L, index);
}

void Converter<haylen::math::Circle2D>::push(lua_State* L, const haylen::math::Circle2D& value) {
    Userdata::emplace<haylen::math::Circle2D>(L, value);
}

haylen::math::Circle2D Converter<haylen::math::Circle2D>::read(lua_State* L, int index) {
    if (const haylen::math::Circle2D* value = Userdata::test<haylen::math::Circle2D>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Circle2D or table with center and radius");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::pointComponent(L, table, "center", 1), TypeConverter::numberComponent(L, table, "radius", 2)};
}

bool Converter<haylen::math::Circle2D>::is(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return Userdata::test<haylen::math::Circle2D>(L, index) != nullptr;
    }

    const bool named = lua_getfield(L, index, "radius") != LUA_TNIL;
    lua_pop(L, 1);
    return named || lua_rawlen(L, index) == 2;
}

void Converter<haylen::math::Segment2D>::push(lua_State* L, const haylen::math::Segment2D& value) {
    Userdata::emplace<haylen::math::Segment2D>(L, value);
}

haylen::math::Segment2D Converter<haylen::math::Segment2D>::read(lua_State* L, int index) {
    if (const haylen::math::Segment2D* value = Userdata::test<haylen::math::Segment2D>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "Segment2D or table with start and end");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::pointComponent(L, table, "start", 1), TypeConverter::pointComponent(L, table, "end", 2)};
}

void Converter<haylen::math::Insets>::push(lua_State* L, const haylen::math::Insets& value) {
    lua_createtable(L, 0, 4);
    lua_pushnumber(L, static_cast<lua_Number>(value.left));
    lua_setfield(L, -2, "left");
    lua_pushnumber(L, static_cast<lua_Number>(value.top));
    lua_setfield(L, -2, "top");
    lua_pushnumber(L, static_cast<lua_Number>(value.right));
    lua_setfield(L, -2, "right");
    lua_pushnumber(L, static_cast<lua_Number>(value.bottom));
    lua_setfield(L, -2, "bottom");
}

haylen::math::Insets Converter<haylen::math::Insets>::read(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        return haylen::math::Insets::uniform(Stack::read<float>(L, index));
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "number or table with left, top, right and bottom");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "left", 1), TypeConverter::numberComponent(L, table, "top", 2), TypeConverter::numberComponent(L, table, "right", 3), TypeConverter::numberComponent(L, table, "bottom", 4)};
}

void Converter<haylen::math::EasingCurve>::push(lua_State* L, const haylen::math::EasingCurve& value) {
    using Kind = haylen::math::EasingCurve::Kind;
    const std::array<float, 4>& parameters = value.getParameters();
    switch (value.getKind()) {
    case Kind::Preset:
        Stack::push(L, value.getType());
        return;
    case Kind::Parametric: {
        const bool back = value.getType() == haylen::math::Easing::Type::BackIn || value.getType() == haylen::math::Easing::Type::BackOut || value.getType() == haylen::math::Easing::Type::BackInOut;
        lua_createtable(L, 0, 3);
        Stack::push(L, value.getType());
        lua_setfield(L, -2, "curve");
        Stack::push(L, parameters[0]);
        lua_setfield(L, -2, back ? "overshoot" : "amplitude");
        if (!back) {
            Stack::push(L, parameters[1]);
            lua_setfield(L, -2, "period");
        }

        return;
    }
    case Kind::Steps:
        lua_createtable(L, 0, 2);
        Stack::push(L, static_cast<int>(parameters[0]));
        lua_setfield(L, -2, "steps");
        Stack::push(L, value.getStepPosition());
        lua_setfield(L, -2, "position");
        return;
    case Kind::CubicBezier:
        lua_createtable(L, 0, 1);
        Stack::push(L, std::vector<float>(parameters.begin(), parameters.end()));
        lua_setfield(L, -2, "cubicBezier");
        return;
    case Kind::Points: {
        lua_createtable(L, 0, 1);
        const std::span<const haylen::math::Vec2> points = value.getPoints();
        Stack::push(L, std::vector<haylen::math::Vec2>(points.begin(), points.end()));
        lua_setfield(L, -2, "points");
        return;
    }
    case Kind::Custom:
        break;
    }

    Userdata::emplace<haylen::math::EasingCurve>(L, value);
}

haylen::math::EasingCurve Converter<haylen::math::EasingCurve>::readFunction(lua_State* L, int index, int owner) {
    auto function = std::make_shared<const Owners::Function>(L, index, owner);
    lua_State* main = Runtime::getMainThread(L);
    // clang-format off
    return haylen::math::EasingCurve::custom([function, main](float t) {
        if (!function->push(main)) {
            return t;
        }

        lua_pushnumber(main, static_cast<lua_Number>(t));
        Runtime::protectedCall(main, 1, 1);
        const bool number = lua_type(main, -1) == LUA_TNUMBER;
        const lua_Number value = lua_tonumber(main, -1);
        lua_pop(main, 1);

        if (!number) {
            throw std::runtime_error("An easing function must return a number.");
        }

        if (!Converter<float>::fits(value)) {
            throw std::runtime_error("An easing function must return a number from -3.4028234663853e+38 to 3.4028234663853e+38.");
        }

        return static_cast<float>(value);
    });
    // clang-format on
}

// A name is a standard curve or a curve that an app or a plugin added to the easings of the engine.
haylen::math::EasingCurve Converter<haylen::math::EasingCurve>::readName(lua_State* L, int index) {
    const char* name = lua_tostring(L, index);
    if (const std::optional<haylen::math::Easing::Type> standard = haylen::math::Easing::parse(name)) {
        return haylen::math::EasingCurve(*standard);
    }

    if (const haylen::math::EasingCurve* added = Runtime::getEngine(L).getService<haylen::core::EasingRegistry>().find(name)) {
        return *added;
    }

    throw std::runtime_error(std::format("There is no easing curve named \"{}\". Use a standard curve, such as \"quadOut\", or add the curve with \"tween.addEasing\" first.", name));
}

haylen::math::EasingCurve Converter<haylen::math::EasingCurve>::read(lua_State* L, int index) {
    if (const haylen::math::EasingCurve* curve = Userdata::test<haylen::math::EasingCurve>(L, index)) {
        return *curve;
    }

    if (lua_type(L, index) == LUA_TSTRING) {
        return readName(L, index);
    }

    if (lua_isfunction(L, index)) {
        return readFunction(L, index, 0);
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "easing curve name, function or table");
    }

    const int table = lua_absindex(L, index);
    const Options fields(L, table, {TypeConverter::kEasingFields});

    if (lua_getfield(L, table, "steps") != LUA_TNIL) {
        lua_pop(L, 1);
        int count = 0;
        fields.read("steps", count);
        haylen::math::Easing::StepPosition position = haylen::math::Easing::StepPosition::End;
        fields.read("position", position);
        return haylen::math::EasingCurve::steps(count, position);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "cubicBezier") != LUA_TNIL) {
        const std::vector<float> handles = Stack::read<std::vector<float>>(L, -1);
        lua_pop(L, 1);
        if (handles.size() != 4) {
            throw std::runtime_error("A \"cubicBezier\" curve needs the four numbers \"x1\", \"y1\", \"x2\" and \"y2\".");
        }

        return haylen::math::EasingCurve::cubicBezier(handles[0], handles[1], handles[2], handles[3]);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "points") != LUA_TNIL) {
        if (!lua_istable(L, -1)) {
            throw std::runtime_error(std::format("The \"points\" of an easing curve are a list of heights or of {{x, y}} points, not a {}.", luaL_typename(L, -1)));
        }

        std::vector<haylen::math::Vec2> points;
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer point = 1; point <= count; ++point) {
            lua_rawgeti(L, -1, point);
            if (lua_type(L, -1) == LUA_TNUMBER) {
                const float x = count > 1 ? static_cast<float>(point - 1) / static_cast<float>(count - 1) : 0.0F;
                points.push_back({x, Converter<float>::fromNumber(lua_tonumber(L, -1))});
            } else {
                points.push_back(Stack::read<haylen::math::Vec2>(L, -1));
            }

            lua_pop(L, 1);
        }

        lua_pop(L, 1);
        return haylen::math::EasingCurve::points(std::move(points));
    }

    lua_pop(L, 1);

    haylen::math::Easing::Type curve = haylen::math::Easing::Type::Linear;
    fields.read("curve", curve);
    if (lua_getfield(L, table, "overshoot") != LUA_TNIL) {
        const auto overshoot = Converter<float>::fromNumber(ValueCheck::readNumber(L, -1));
        lua_pop(L, 1);
        return haylen::math::EasingCurve::back(curve, overshoot);
    }

    lua_pop(L, 1);

    float amplitude = haylen::math::Easing::kElasticAmplitude;
    float period = haylen::math::Easing::kElasticPeriod;
    lua_getfield(L, table, "amplitude");
    lua_getfield(L, table, "period");
    const bool elastic = !lua_isnil(L, -1) || !lua_isnil(L, -2);
    lua_pop(L, 2);

    if (elastic) {
        fields.read("amplitude", amplitude);
        fields.read("period", period);
        return haylen::math::EasingCurve::elastic(curve, amplitude, period);
    }

    return haylen::math::EasingCurve(curve);
}

void Converter<haylen::audio::Listener>::push(lua_State* L, const haylen::audio::Listener& value) {
    lua_createtable(L, 0, 4);
    Stack::push(L, value.position);
    lua_setfield(L, -2, "position");
    Stack::push(L, value.forward);
    lua_setfield(L, -2, "forward");
    Stack::push(L, value.up);
    lua_setfield(L, -2, "up");
    Stack::push(L, value.velocity);
    lua_setfield(L, -2, "velocity");
}

haylen::audio::Listener Converter<haylen::audio::Listener>::read(lua_State* L, int index) {
    ValueCheck::requireType(L, index, LUA_TTABLE);
    const Options fields(L, index, {kFields});
    haylen::audio::Listener listener;
    fields.read("position", listener.position);
    fields.read("forward", listener.forward);
    fields.read("up", listener.up);
    fields.read("velocity", listener.velocity);
    return listener;
}

void Converter<haylen::math::FloatRange>::push(lua_State* L, haylen::math::FloatRange value) {
    lua_createtable(L, 2, 0);
    Stack::push(L, value.min);
    lua_rawseti(L, -2, 1);
    Stack::push(L, value.max);
    lua_rawseti(L, -2, 2);
}

haylen::math::FloatRange Converter<haylen::math::FloatRange>::read(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        const auto value = Stack::read<float>(L, index);
        return {value, value};
    }

    if (!lua_istable(L, index)) {
        ValueCheck::failType(L, index, "number or {min, max} pair");
    }

    const int table = lua_absindex(L, index);
    lua_rawgeti(L, table, 1);
    lua_rawgeti(L, table, 2);
    if (lua_rawlen(L, table) != 2 || lua_type(L, -2) != LUA_TNUMBER || lua_type(L, -1) != LUA_TNUMBER) {
        ValueCheck::fail(L, index, "a range needs a number or the pair {min, max}");
    }

    const haylen::math::FloatRange range{Converter<float>::fromNumber(lua_tonumber(L, -2)), Converter<float>::fromNumber(lua_tonumber(L, -1))};
    lua_pop(L, 2);
    return range;
}

haylen::text::Style TypeConverter::readTextStyle(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::text::Style style;
    if (lua_isnoneornil(L, index)) {
        return style;
    }

    ValueCheck::requireType(L, index, LUA_TTABLE);
    // clang-format off
    Table::readFields(L, index, kTextStyleFields, extraFields, [L, &style](std::string_view key) {
        if (key == "size") {
            Table::readValue(L, key, style.size);
        } else if (key == "color") {
            Table::readValue(L, key, style.color);
        } else if (key == "outlineWidth") {
            Table::readValue(L, key, style.outlineWidth);
        } else if (key == "outlineColor") {
            Table::readValue(L, key, style.outlineColor);
        } else if (key == "shadowOffset") {
            Table::readValue(L, key, style.shadowOffset);
        } else if (key == "shadowColor") {
            Table::readValue(L, key, style.shadowColor);
        } else if (key == "shadowBlur") {
            Table::readValue(L, key, style.shadowBlur);
        } else if (key == "gradient") {
            style.gradient = readTextGradient(L, -1);
        } else if (key == "align") {
            Table::readValue(L, key, style.align);
        } else if (key == "maxWidth") {
            Table::readValue(L, key, style.maxWidth);
        } else if (key == "maxHeight") {
            Table::readValue(L, key, style.maxHeight);
        } else if (key == "minScale") {
            Table::readValue(L, key, style.minScale);
            if (!(style.minScale > 0.0F && style.minScale <= 1.0F)) {
                throw std::runtime_error("The \"minScale\" of a text style is a share of its size above 0 and at most 1.");
            }
        } else if (key == "wrap") {
            Table::readValue(L, key, style.wrap);
        } else if (key == "balance") {
            Table::readValue(L, key, style.balance);
        } else if (key == "lineSpacing") {
            Table::readValue(L, key, style.lineSpacing);
        } else if (key == "lineHeight") {
            Table::readValue(L, key, style.lineHeight);
        } else if (key == "anchor") {
            Table::readValue(L, key, style.anchor);
        } else if (key == "rotation") {
            Table::readValue(L, key, style.rotation);
        } else if (key == "scale") {
            Table::readValue(L, key, style.scale);
        } else if (key == "bold") {
            Table::readValue(L, key, style.bold);
        } else if (key == "italic") {
            Table::readValue(L, key, style.italic);
        } else if (key == "underline") {
            Table::readValue(L, key, style.underline);
        } else if (key == "strike") {
            Table::readValue(L, key, style.strike);
        } else if (key == "direction") {
            Table::readValue(L, key, style.direction);
        } else if (key == "language") {
            Table::readValue(L, key, style.language);
        } else if (key == "pixelSnap") {
            Table::readValue(L, key, style.pixelSnap);
        } else if (key == "ligatures") {
            Table::readValue(L, key, style.ligatures);
        } else if (key == "code") {
            Table::readValue(L, key, style.code);
        }
    });
    // clang-format on
    return style;
}

haylen::text::Gradient TypeConverter::readTextGradient(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        throw std::invalid_argument("A text gradient is a table with \"stops\" or \"colors\", such as {colors = {'#FFFFE9A0', '#FFC8861E'}}.");
    }

    std::array<haylen::text::Gradient::Stop, haylen::text::Gradient::kMaxStops> stops{};
    std::size_t count = 0;
    bool listsStops = false;
    bool listsColors = false;
    float angle = haylen::text::Gradient::kDown;
    // clang-format off
    Table::readFields(L, index, kTextGradientFields, {}, [&](std::string_view key) {
        if (key == "angle") {
            Table::readValue(L, key, angle);
            return;
        }

        listsStops = listsStops || key == "stops";
        listsColors = listsColors || key == "colors";
        count = readTextGradientStops(L, key, stops);
    });
    // clang-format on

    if (listsStops == listsColors) {
        throw std::invalid_argument("A gradient takes its colors from either \"stops\" or \"colors\".");
    }

    if (listsColors) {
        for (std::size_t stop = 0; stop < count; ++stop) {
            stops[stop].offset = count > 1 ? static_cast<float>(stop) / static_cast<float>(count - 1) : 0.0F;
        }
    }

    return haylen::text::Gradient(std::span(stops.data(), count), angle);
}

// Reads the list on top of the stack, of offset and color pairs for `stops` or of colors for `colors`, and returns how many it holds.
std::size_t TypeConverter::readTextGradientStops(lua_State* L, std::string_view key, std::array<haylen::text::Gradient::Stop, haylen::text::Gradient::kMaxStops>& stops) {
    const bool paired = key == "stops";
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(paired ? "The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}." : "The colors of a gradient are a list of colors.");
    }

    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    if (count > haylen::text::Gradient::kMaxStops) {
        throw std::invalid_argument("A text gradient holds at most 4 color stops.");
    }

    for (std::size_t index = 0; index < count; ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index) + 1);
        if (!paired) {
            Table::readValue(L, key, stops[index].color);
            lua_pop(L, 1);
            continue;
        }

        if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 2) {
            throw std::invalid_argument("The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}.");
        }

        lua_rawgeti(L, -1, 1);
        Table::readValue(L, key, stops[index].offset);
        lua_rawgeti(L, -2, 2);
        Table::readValue(L, key, stops[index].color);
        lua_pop(L, 3);
    }

    return count;
}

std::string_view TypeConverter::readBytes(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        return {text, length};
    }

    if (const varn::dataview::DataView* view = varn::dataview::DataViewModule::test(L, index)) {
        return {reinterpret_cast<const char*>(view->data()), view->size()};
    }

    if (const haylen::core::FloatBuffer* buffer = Userdata::test<haylen::core::FloatBuffer>(L, index)) {
        const std::span<const float> values = buffer->getValues();
        return {reinterpret_cast<const char*>(values.data()), values.size_bytes()};
    }

    throw std::invalid_argument(std::string("Bytes come as a string, a float buffer or a data view that was not released, not as a ") + luaL_typename(L, index) + ".");
}

haylen::graphics::Texture::Options TypeConverter::readTextureOptions(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields, const haylen::graphics::Texture::Options& defaults) {
    haylen::graphics::Texture::Options options = defaults;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    // The option `wrap` sets every axis, and the wraps of single axes replace it on their axes, whatever order the table holds them in.
    ValueCheck::requireType(L, index, LUA_TTABLE);
    std::array<std::optional<haylen::graphics::Texture::Wrap>, 4> wraps{};
    // clang-format off
    Table::readFields(L, index, kTextureOptionFields, extraFields, [L, &options, &wraps](std::string_view key) {
        if (key == "filter") {
            Table::readValue(L, key, options.filter);
        } else if (key == "minFilter") {
            Table::readValue(L, key, options.minFilter.emplace());
        } else if (key == "mipFilter") {
            Table::readValue(L, key, options.mipFilter.emplace());
        } else if (key == "wrap") {
            Table::readValue(L, key, wraps[0].emplace());
        } else if (key == "wrapU") {
            Table::readValue(L, key, wraps[1].emplace());
        } else if (key == "wrapV") {
            Table::readValue(L, key, wraps[2].emplace());
        } else if (key == "wrapW") {
            Table::readValue(L, key, wraps[3].emplace());
        } else if (key == "mipmaps") {
            bool mipmaps = false;
            Table::readValue(L, key, mipmaps);
            options.mipmaps = mipmaps;
        } else if (key == "anisotropy") {
            int anisotropy = 1;
            Table::readValue(L, key, anisotropy);
            options.anisotropy = anisotropy;
        } else if (key == "lodBias") {
            Table::readValue(L, key, options.lodBias);
        } else if (key == "minLod") {
            Table::readValue(L, key, options.minLod);
        } else if (key == "maxLod") {
            Table::readValue(L, key, options.maxLod);
        } else if (key == "borderColor") {
            Table::readValue(L, key, options.borderColor);
        } else if (key == "colorSpace") {
            Table::readValue(L, key, options.colorSpace.emplace());
        }
    });
    // clang-format on
    if (wraps[0]) {
        options.setWrap(*wraps[0]);
    }

    options.wrapU = wraps[1].value_or(options.wrapU);
    options.wrapV = wraps[2].value_or(options.wrapV);
    options.wrapW = wraps[3].value_or(options.wrapW);
    return options;
}

} // namespace haylen::lua
