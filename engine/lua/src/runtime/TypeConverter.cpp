#include "haylen/lua/TypeConverter.hpp"

#include <array>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua {

const TypeConverter::NameTable<haylen::graphics2d::Renderer2D::SortMode, 3> TypeConverter::kSortModes = {{{"layer", haylen::graphics2d::Renderer2D::SortMode::Layer}, {"depth", haylen::graphics2d::Renderer2D::SortMode::Depth}, {"y", haylen::graphics2d::Renderer2D::SortMode::Y}}};
const TypeConverter::NameTable<haylen::graphics2d::ImageBlend::Pattern, 6> TypeConverter::kBlendPatterns = {{{"dissolve", haylen::graphics2d::ImageBlend::Pattern::Dissolve}, {"pixelate", haylen::graphics2d::ImageBlend::Pattern::Pixelate}, {"radial", haylen::graphics2d::ImageBlend::Pattern::Radial}, {"iris", haylen::graphics2d::ImageBlend::Pattern::Iris}, {"pageTurn", haylen::graphics2d::ImageBlend::Pattern::PageTurn}, {"mask", haylen::graphics2d::ImageBlend::Pattern::Mask}}};
const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Kind, 24> TypeConverter::kTransitions = {{
    {"fade", haylen::graphics2d::SceneTransition::Kind::Fade}, {"crossFade", haylen::graphics2d::SceneTransition::Kind::CrossFade}, {"moveIn", haylen::graphics2d::SceneTransition::Kind::MoveIn}, {"slideIn", haylen::graphics2d::SceneTransition::Kind::SlideIn}, {"push", haylen::graphics2d::SceneTransition::Kind::Push}, {"shrinkGrow", haylen::graphics2d::SceneTransition::Kind::ShrinkGrow}, {"flipX", haylen::graphics2d::SceneTransition::Kind::FlipX}, {"flipY", haylen::graphics2d::SceneTransition::Kind::FlipY}, {"zoomFlip", haylen::graphics2d::SceneTransition::Kind::ZoomFlip}, {"rotoZoom", haylen::graphics2d::SceneTransition::Kind::RotoZoom}, {"jumpZoom", haylen::graphics2d::SceneTransition::Kind::JumpZoom}, {"splitColumns", haylen::graphics2d::SceneTransition::Kind::SplitColumns}, {"splitRows", haylen::graphics2d::SceneTransition::Kind::SplitRows}, {"turnOffTiles", haylen::graphics2d::SceneTransition::Kind::TurnOffTiles}, {"fadeTiles", haylen::graphics2d::SceneTransition::Kind::FadeTiles}, {"pageTurn", haylen::graphics2d::SceneTransition::Kind::PageTurn}, {"radialClockwise", haylen::graphics2d::SceneTransition::Kind::RadialClockwise}, {"radialCounterclockwise", haylen::graphics2d::SceneTransition::Kind::RadialCounterclockwise}, {"wipe", haylen::graphics2d::SceneTransition::Kind::Wipe}, {"inOut", haylen::graphics2d::SceneTransition::Kind::InOut}, {"outIn", haylen::graphics2d::SceneTransition::Kind::OutIn}, {"iris", haylen::graphics2d::SceneTransition::Kind::Iris}, {"dissolve", haylen::graphics2d::SceneTransition::Kind::Dissolve}, {"pixelate", haylen::graphics2d::SceneTransition::Kind::Pixelate},
}};
const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Direction, 8> TypeConverter::kDirections = {{{"left", haylen::graphics2d::SceneTransition::Direction::Left}, {"right", haylen::graphics2d::SceneTransition::Direction::Right}, {"up", haylen::graphics2d::SceneTransition::Direction::Up}, {"down", haylen::graphics2d::SceneTransition::Direction::Down}, {"upLeft", haylen::graphics2d::SceneTransition::Direction::UpLeft}, {"upRight", haylen::graphics2d::SceneTransition::Direction::UpRight}, {"downLeft", haylen::graphics2d::SceneTransition::Direction::DownLeft}, {"downRight", haylen::graphics2d::SceneTransition::Direction::DownRight}}};
const TypeConverter::NameTable<haylen::input::InputDevice, 3> TypeConverter::kDevices = {{{"keyboardMouse", haylen::input::InputDevice::KeyboardMouse}, {"touch", haylen::input::InputDevice::Touch}, {"gamepad", haylen::input::InputDevice::Gamepad}}};
const TypeConverter::NameTable<haylen::input::GamepadLabels, 4> TypeConverter::kGamepadLabels = {{{"unknown", haylen::input::GamepadLabels::Unknown}, {"letters", haylen::input::GamepadLabels::Letters}, {"swappedLetters", haylen::input::GamepadLabels::SwappedLetters}, {"shapes", haylen::input::GamepadLabels::Shapes}}};
const TypeConverter::NameTable<haylen::input::TouchPhase, 5> TypeConverter::kPhases = {{{"began", haylen::input::TouchPhase::Began}, {"moved", haylen::input::TouchPhase::Moved}, {"stationary", haylen::input::TouchPhase::Stationary}, {"ended", haylen::input::TouchPhase::Ended}, {"cancelled", haylen::input::TouchPhase::Cancelled}}};
const TypeConverter::NameTable<haylen::platform::Window::Passthrough, 3> TypeConverter::kPassthroughs = {{{"off", haylen::platform::Window::Passthrough::Off}, {"whole", haylen::platform::Window::Passthrough::Whole}, {"regions", haylen::platform::Window::Passthrough::Regions}}};
const TypeConverter::NameTable<haylen::platform::TextInput::Action, 4> TypeConverter::kTextActions = {{{"submit", haylen::platform::TextInput::Action::Submit}, {"next", haylen::platform::TextInput::Action::Next}, {"cancel", haylen::platform::TextInput::Action::Cancel}, {"dismissed", haylen::platform::TextInput::Action::Dismissed}}};
const TypeConverter::NameTable<haylen::core::MotionReduction, 3> TypeConverter::kMotionReductions = {{{"keep", haylen::core::MotionReduction::Keep}, {"shorten", haylen::core::MotionReduction::Shorten}, {"skip", haylen::core::MotionReduction::Skip}}};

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

    if (lua_type(L, -1) != LUA_TNUMBER) {
        luaL_error(L, "Expected a number in field \"%s\".", name);
    }

    const auto value = Converter<float>::fromNumber(L, lua_tonumber(L, -1));
    lua_pop(L, 1);
    return value;
}

haylen::math::Vec2 TypeConverter::pointComponent(lua_State* L, int table, const char* name, lua_Integer position) {
    pushComponent(L, table, name, position);
    if (!Stack::is<haylen::math::Vec2>(L, -1)) {
        luaL_error(L, "Expected a point in field \"%s\".", name);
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
        luaL_typeerror(L, index, "Vec2 or table with x and y");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2)};
}

bool Converter<haylen::math::Vec2>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Vec2>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Vec3 Converter<haylen::math::Vec3>::read(lua_State* L, int index) {
    if (const haylen::math::Vec3* value = Userdata::test<haylen::math::Vec3>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "Vec3 or table with x, y and z");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3)};
}

bool Converter<haylen::math::Vec3>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Vec3>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Vec4 Converter<haylen::math::Vec4>::read(lua_State* L, int index) {
    if (const haylen::math::Vec4* value = Userdata::test<haylen::math::Vec4>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "Vec4 or table with x, y, z and w");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3), TypeConverter::numberComponent(L, table, "w", 4)};
}

bool Converter<haylen::math::Vec4>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Vec4>(L, index) != nullptr || lua_istable(L, index);
}

void TypeConverter::readMatrixValues(lua_State* L, int index, std::span<float> values, const char* expected) {
    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, expected);
    }

    const int table = lua_absindex(L, index);
    if (lua_rawlen(L, table) != values.size()) {
        luaL_error(L, "A matrix table lists its %d numbers by columns, and this one holds %d values.", static_cast<int>(values.size()), static_cast<int>(lua_rawlen(L, table)));
    }

    for (std::size_t place = 0; place < values.size(); ++place) {
        if (lua_rawgeti(L, table, static_cast<lua_Integer>(place + 1)) != LUA_TNUMBER) {
            luaL_error(L, "The value %d of a matrix table must be a number.", static_cast<int>(place + 1));
        }

        values[place] = Converter<float>::fromNumber(L, lua_tonumber(L, -1));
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
        luaL_typeerror(L, index, "Quat or table with x, y, z and w");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "z", 3), TypeConverter::numberComponent(L, table, "w", 4)};
}

bool Converter<haylen::math::Quat>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Quat>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Plane Converter<haylen::math::Plane>::read(lua_State* L, int index) {
    if (const haylen::math::Plane* value = Userdata::test<haylen::math::Plane>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "Plane or table with normal and distance");
    }

    const int table = lua_absindex(L, index);
    TypeConverter::pushComponent(L, table, "normal", 1);
    const haylen::math::Vec3 normal = Stack::read<haylen::math::Vec3>(L, -1);
    lua_pop(L, 1);
    return haylen::math::Plane::fromNormal(normal, TypeConverter::numberComponent(L, table, "distance", 2));
}

haylen::math::Rect Converter<haylen::math::Rect>::read(lua_State* L, int index) {
    if (const haylen::math::Rect* value = Userdata::test<haylen::math::Rect>(L, index)) {
        return *value;
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "Rect or table with x, y, width and height");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "x", 1), TypeConverter::numberComponent(L, table, "y", 2), TypeConverter::numberComponent(L, table, "width", 3), TypeConverter::numberComponent(L, table, "height", 4)};
}

bool Converter<haylen::math::Rect>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Rect>(L, index) != nullptr || lua_istable(L, index);
}

haylen::math::Color Converter<haylen::math::Color>::read(lua_State* L, int index) {
    if (const haylen::math::Color* value = Userdata::test<haylen::math::Color>(L, index)) {
        return *value;
    }

    if (lua_type(L, index) == LUA_TSTRING) {
        const std::optional<haylen::math::Color> parsed = haylen::math::Color::parse(lua_tostring(L, index));
        if (!parsed) {
            luaL_argerror(L, index, "invalid color text, expected #RRGGBB or #AARRGGBB");
        }

        return *parsed;
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "Color, color text or table with r, g and b");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "r", 1), TypeConverter::numberComponent(L, table, "g", 2), TypeConverter::numberComponent(L, table, "b", 3), TypeConverter::numberComponent(L, table, "a", 4, 1.0F)};
}

bool Converter<haylen::math::Color>::is(lua_State* L, int index) {
    return Userdata::test<haylen::math::Color>(L, index) != nullptr || lua_type(L, index) == LUA_TSTRING || lua_istable(L, index);
}

haylen::math::Circle Converter<haylen::math::Circle>::read(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "table with center and radius");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::pointComponent(L, table, "center", 1), TypeConverter::numberComponent(L, table, "radius", 2)};
}

bool Converter<haylen::math::Circle>::is(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return false;
    }

    const bool named = lua_getfield(L, index, "radius") != LUA_TNIL;
    lua_pop(L, 1);
    return named || lua_rawlen(L, index) == 2;
}

haylen::math::Segment2D Converter<haylen::math::Segment2D>::read(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "table with start and end");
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
        luaL_typeerror(L, index, "number or table with left, top, right and bottom");
    }

    const int table = lua_absindex(L, index);
    return {TypeConverter::numberComponent(L, table, "left", 1), TypeConverter::numberComponent(L, table, "top", 2), TypeConverter::numberComponent(L, table, "right", 3), TypeConverter::numberComponent(L, table, "bottom", 4)};
}

void Converter<haylen::graphics2d::PartColors>::push(lua_State* L, const haylen::graphics2d::PartColors& value) {
    lua_createtable(L, 0, 4);
    Stack::push(L, value.red);
    lua_setfield(L, -2, "red");
    Stack::push(L, value.green);
    lua_setfield(L, -2, "green");
    Stack::push(L, value.blue);
    lua_setfield(L, -2, "blue");
    Stack::push(L, value.yellow);
    lua_setfield(L, -2, "yellow");
}

haylen::graphics2d::PartColors Converter<haylen::graphics2d::PartColors>::read(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    Table::checkFields(L, table, {TypeConverter::kPartColorFields});
    haylen::graphics2d::PartColors colors;
    Table::readField(L, table, "red", colors.red);
    Table::readField(L, table, "green", colors.green);
    Table::readField(L, table, "blue", colors.blue);
    Table::readField(L, table, "yellow", colors.yellow);
    return colors;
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

haylen::math::EasingCurve Converter<haylen::math::EasingCurve>::read(lua_State* L, int index) {
    if (const haylen::math::EasingCurve* curve = Userdata::test<haylen::math::EasingCurve>(L, index)) {
        return *curve;
    }

    if (lua_type(L, index) == LUA_TSTRING) {
        return haylen::math::EasingCurve(Stack::read<haylen::math::Easing::Type>(L, index));
    }

    if (lua_isfunction(L, index)) {
        return readFunction(L, index, 0);
    }

    if (!lua_istable(L, index)) {
        luaL_typeerror(L, index, "easing curve name, function or table");
    }

    const int table = lua_absindex(L, index);
    Table::checkFields(L, table, {TypeConverter::kEasingFields});

    if (lua_getfield(L, table, "steps") != LUA_TNIL) {
        lua_pop(L, 1);
        int count = 0;
        Table::readField(L, table, "steps", count);
        haylen::math::Easing::StepPosition position = haylen::math::Easing::StepPosition::End;
        Table::readField(L, table, "position", position);
        return haylen::math::EasingCurve::steps(count, position);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "cubicBezier") != LUA_TNIL) {
        const std::vector<float> handles = Stack::read<std::vector<float>>(L, -1);
        lua_pop(L, 1);
        if (handles.size() != 4) {
            luaL_error(L, "A \"cubicBezier\" curve needs the four numbers \"x1\", \"y1\", \"x2\" and \"y2\".");
        }

        return haylen::math::EasingCurve::cubicBezier(handles[0], handles[1], handles[2], handles[3]);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "points") != LUA_TNIL) {
        if (!lua_istable(L, -1)) {
            luaL_error(L, "The \"points\" of an easing curve are a list of heights or of {x, y} points, not a %s.", luaL_typename(L, -1));
        }

        std::vector<haylen::math::Vec2> points;
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer point = 1; point <= count; ++point) {
            lua_rawgeti(L, -1, point);
            if (lua_type(L, -1) == LUA_TNUMBER) {
                const float x = count > 1 ? static_cast<float>(point - 1) / static_cast<float>(count - 1) : 0.0F;
                points.push_back({x, Converter<float>::fromNumber(L, lua_tonumber(L, -1))});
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
    Table::readField(L, table, "curve", curve);
    if (lua_getfield(L, table, "overshoot") != LUA_TNIL) {
        const auto overshoot = Converter<float>::fromNumber(L, luaL_checknumber(L, -1));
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
        Table::readField(L, table, "amplitude", amplitude);
        Table::readField(L, table, "period", period);
        return haylen::math::EasingCurve::elastic(curve, amplitude, period);
    }

    return haylen::math::EasingCurve(curve);
}

void Converter<haylen::graphics2d::SpriteEffect>::push(lua_State* L, const haylen::graphics2d::SpriteEffect& value) {
    lua_createtable(L, 0, 8);
    Stack::push(L, value.dissolve);
    lua_setfield(L, -2, "dissolve");
    Stack::push(L, value.dissolveEdge);
    lua_setfield(L, -2, "dissolveEdge");
    Stack::push(L, value.dissolveSize);
    lua_setfield(L, -2, "dissolveSize");
    Stack::push(L, value.dissolveColor);
    lua_setfield(L, -2, "dissolveColor");
    Stack::push(L, value.outlineWidth);
    lua_setfield(L, -2, "outlineWidth");
    Stack::push(L, value.outlineColor);
    lua_setfield(L, -2, "outlineColor");
    Stack::push(L, value.glowSize);
    lua_setfield(L, -2, "glowSize");
    Stack::push(L, value.glowColor);
    lua_setfield(L, -2, "glowColor");
}

haylen::graphics2d::SpriteEffect Converter<haylen::graphics2d::SpriteEffect>::read(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    Table::checkFields(L, table, {TypeConverter::kSpriteEffectFields});
    haylen::graphics2d::SpriteEffect effect;
    Table::readField(L, table, "dissolve", effect.dissolve);
    Table::readField(L, table, "dissolveEdge", effect.dissolveEdge);
    Table::readField(L, table, "dissolveSize", effect.dissolveSize);
    Table::readField(L, table, "dissolveColor", effect.dissolveColor);
    Table::readField(L, table, "outlineWidth", effect.outlineWidth);
    Table::readField(L, table, "outlineColor", effect.outlineColor);
    Table::readField(L, table, "glowSize", effect.glowSize);
    Table::readField(L, table, "glowColor", effect.glowColor);

    // Properties of sprites read effects outside a protected call, so a problem becomes a Lua error here.
    std::string problem;
    try {
        effect.validate();
    } catch (const std::invalid_argument& error) {
        problem = error.what();
    }

    if (!problem.empty()) {
        luaL_error(L, "%s", problem.c_str());
    }

    return effect;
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
    luaL_checktype(L, index, LUA_TTABLE);
    Table::checkFields(L, index, {kFields});
    haylen::audio::Listener listener;
    Table::readField(L, index, "position", listener.position);
    Table::readField(L, index, "forward", listener.forward);
    Table::readField(L, index, "up", listener.up);
    Table::readField(L, index, "velocity", listener.velocity);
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
        luaL_typeerror(L, index, "number or {min, max} pair");
    }

    const int table = lua_absindex(L, index);
    lua_rawgeti(L, table, 1);
    lua_rawgeti(L, table, 2);
    if (lua_rawlen(L, table) != 2 || lua_type(L, -2) != LUA_TNUMBER || lua_type(L, -1) != LUA_TNUMBER) {
        luaL_argerror(L, index, "a range needs a number or the pair {min, max}");
    }

    const haylen::math::FloatRange range{Converter<float>::fromNumber(L, lua_tonumber(L, -2)), Converter<float>::fromNumber(L, lua_tonumber(L, -1))};
    lua_pop(L, 2);
    return range;
}

haylen::graphics2d::DrawOrder TypeConverter::readDrawOrder(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::graphics2d::DrawOrder order;
    if (lua_isnoneornil(L, index)) {
        return order;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    Table::readFields(L, index, kDrawOrderFields, extraFields, [L, &order](std::string_view key) {
        if (key == "layer") {
            Table::readValue(L, key, order.layer);
        } else if (key == "depth") {
            Table::readValue(L, key, order.depth);
        } else if (key == "sortOffset") {
            Table::readValue(L, key, order.sortOffset);
        } else if (key == "sortId") {
            Table::readValue(L, key, order.sortId);
        } else if (key == "visibility") {
            Table::readValue(L, key, order.visibility);
        } else if (key == "blend") {
            Table::readValue(L, key, order.blend);
        } else if (key == "material") {
            Table::readValue(L, key, order.material);
        } else if (key == "partMask") {
            Table::readValue(L, key, order.partMask);
        } else if (key == "normalMap") {
            Table::readValue(L, key, order.normalMap);
        } else if (key == "specular") {
            Table::readValue(L, key, order.specular);
        } else if (key == "shininess") {
            Table::readValue(L, key, order.shininess);
        } else if (key == "emission") {
            Table::readValue(L, key, order.emission);
        } else if (key == "lightMask") {
            Table::readValue(L, key, order.lightMask);
        } else if (key == "unshaded") {
            Table::readValue(L, key, order.unshaded);
        } else if (key == "distortion") {
            Table::readValue(L, key, order.distortion);
        }
    });
    // clang-format on
    return order;
}

haylen::text::Style TypeConverter::readTextStyle(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::text::Style style;
    if (lua_isnoneornil(L, index)) {
        return style;
    }

    luaL_checktype(L, index, LUA_TTABLE);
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
                luaL_error(L, "The \"minScale\" of a text style is a share of its size above 0 and at most 1.");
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

    throw std::invalid_argument(std::string("Bytes come as a string or a data view that was not released, not as a ") + luaL_typename(L, index) + ".");
}

haylen::graphics::Texture::Options TypeConverter::readTextureOptions(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::graphics::Texture::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    // The option "wrap" sets every axis, and the wraps of single axes replace it on their axes, whatever order the table holds them in.
    luaL_checktype(L, index, LUA_TTABLE);
    std::array<std::optional<haylen::graphics::Texture::Wrap>, 4> wraps{};
    // clang-format off
    Table::readFields(L, index, kTextureOptionFields, extraFields, [L, &options, &wraps](std::string_view key) {
        if (key == "filter") {
            Table::readValue(L, key, options.filter);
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
        }
    });
    // clang-format on
    options.setWrap(wraps[0].value_or(haylen::graphics::Texture::Wrap::Clamp));
    options.wrapU = wraps[1].value_or(options.wrapU);
    options.wrapV = wraps[2].value_or(options.wrapV);
    options.wrapW = wraps[3].value_or(options.wrapW);
    return options;
}

haylen::graphics2d::SpriteInstance TypeConverter::readSpriteInstance(lua_State* L, int index, const haylen::graphics::Texture& texture, haylen::graphics2d::SpriteInstance base, std::initializer_list<Table::FieldNames> extraFields) {
    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    Table::readFields(L, index, kSpriteInstanceFields, extraFields, [L, &base](std::string_view key) {
        if (key == "x") {
            Table::readValue(L, key, base.position.x);
        } else if (key == "y") {
            Table::readValue(L, key, base.position.y);
        } else if (key == "width") {
            Table::readValue(L, key, base.size.x);
        } else if (key == "height") {
            Table::readValue(L, key, base.size.y);
        } else if (key == "source") {
            Table::readValue(L, key, base.source);
        } else if (key == "pivotX") {
            Table::readValue(L, key, base.pivot.x);
        } else if (key == "pivotY") {
            Table::readValue(L, key, base.pivot.y);
        } else if (key == "rotation") {
            Table::readValue(L, key, base.rotation);
        } else if (key == "tilt") {
            Table::readValue(L, key, base.tilt);
        } else if (key == "color") {
            Table::readValue(L, key, base.color);
        } else if (key == "flash") {
            Table::readValue(L, key, base.flash);
        } else if (key == "flipHorizontal") {
            Table::readValue(L, key, base.flip.horizontal);
        } else if (key == "flipVertical") {
            Table::readValue(L, key, base.flip.vertical);
        } else if (key == "flipDiagonal") {
            Table::readValue(L, key, base.flip.diagonal);
        }
    });
    // clang-format on

    if (base.size.isZero()) {
        base.size = base.source.isEmpty() ? texture.getSize() : base.source.getSize();
    }

    return base;
}

} // namespace haylen::lua
