#pragma once

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/InputDevice.hpp"
#include "haylen/input/TouchPhase.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Capsule3D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/DualQuat.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Segment3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::lua {

// Reads the option tables of engine types and holds the component and name tables their converters share.
class TypeConverter final {
  public:
    static constexpr std::array<std::string_view, 28> kTextStyleFields{"size", "color", "outlineWidth", "outlineColor", "shadowOffset", "shadowColor", "shadowBlur", "gradient", "align", "maxWidth", "maxHeight", "minScale", "wrap", "balance", "lineSpacing", "lineHeight", "anchor", "rotation", "scale", "bold", "italic", "underline", "strike", "direction", "language", "pixelSnap", "ligatures", "code"};
    static constexpr std::array<std::string_view, 3> kTextGradientFields{"stops", "colors", "angle"};
    static constexpr std::array<std::string_view, 14> kTextureOptionFields{"filter", "minFilter", "mipFilter", "wrap", "wrapU", "wrapV", "wrapW", "mipmaps", "anisotropy", "lodBias", "minLod", "maxLod", "borderColor", "colorSpace"};

    // Option readers accept `nil` for the defaults and reject keys outside their own fields and the extra fields the caller reads from the same table.
    [[nodiscard]] static haylen::text::Style readTextStyle(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields = {});

    // Reads a text gradient from `{stops = {{offset, color}, ...}}` or `{colors = {...}}` with an optional `angle`, into the fixed room of its stops, so reading it for every draw allocates nothing.
    [[nodiscard]] static haylen::text::Gradient readTextGradient(lua_State* L, int index);

    // Reads the sampling options of a texture, whose keys that the table lacks take the values of the defaults.
    [[nodiscard]] static haylen::graphics::Texture::Options readTextureOptions(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields = {}, const haylen::graphics::Texture::Options& defaults = {});

    // Reads the bytes of a Lua string, of a float buffer, whose floats are four bytes each, or of a live data view of Varn, which share their memory instead of copying it, valid while the value stays on the stack. Throws `std::invalid_argument` for any other value.
    [[nodiscard]] static std::string_view readBytes(lua_State* L, int index);

    // Pushes a named component of a value that a table writes, or the positional one when the name is absent, so `{x = 1, y = 2}` and `{1, 2}` both work.
    static void pushComponent(lua_State* L, int table, const char* name, lua_Integer position);

  private:
    template <typename T> friend struct Converter;

    [[nodiscard]] static std::size_t readTextGradientStops(lua_State* L, std::string_view key, std::array<haylen::text::Gradient::Stop, haylen::text::Gradient::kMaxStops>& stops);

    static constexpr std::array<std::string_view, 8> kEasingFields{"curve", "overshoot", "amplitude", "period", "steps", "position", "cubicBezier", "points"};

    [[nodiscard]] static float numberComponent(lua_State* L, int table, const char* name, lua_Integer position, std::optional<float> fallback = std::nullopt);
    [[nodiscard]] static double preciseComponent(lua_State* L, int table, const char* name, lua_Integer position);

    // Takes the number of a component off the top of the stack, and throws the error that names its field for any other value.
    [[nodiscard]] static lua_Number popNumber(lua_State* L, const char* name);
    [[nodiscard]] static haylen::math::Vec2 pointComponent(lua_State* L, int table, const char* name, lua_Integer position);

    // Reads the numbers of a matrix from a table that lists them by columns.
    static void readMatrixValues(lua_State* L, int index, std::span<float> values, const char* expected);
};

template <> struct Type<haylen::math::Vec2> {
    static constexpr const char* kName = "haylen.Vec2";
    using Storage = haylen::math::Vec2;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Vec3> {
    static constexpr const char* kName = "haylen.Vec3";
    using Storage = haylen::math::Vec3;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::DVec3> {
    static constexpr const char* kName = "haylen.DVec3";
    using Storage = haylen::math::DVec3;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Vec4> {
    static constexpr const char* kName = "haylen.Vec4";
    using Storage = haylen::math::Vec4;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Mat3> {
    static constexpr const char* kName = "haylen.Mat3";
    using Storage = haylen::math::Mat3;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Mat4> {
    static constexpr const char* kName = "haylen.Mat4";
    using Storage = haylen::math::Mat4;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Quat> {
    static constexpr const char* kName = "haylen.Quat";
    using Storage = haylen::math::Quat;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Plane3D> {
    static constexpr const char* kName = "haylen.Plane3D";
    using Storage = haylen::math::Plane3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Transform3D> {
    static constexpr const char* kName = "haylen.Transform3D";
    using Storage = haylen::math::Transform3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::DualQuat> {
    static constexpr const char* kName = "haylen.DualQuat";
    using Storage = haylen::math::DualQuat;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Circle2D> {
    static constexpr const char* kName = "haylen.Circle2D";
    using Storage = haylen::math::Circle2D;
};

template <> struct Type<haylen::math::Segment2D> {
    static constexpr const char* kName = "haylen.Segment2D";
    using Storage = haylen::math::Segment2D;
};

template <> struct Type<haylen::math::Ray2D> {
    static constexpr const char* kName = "haylen.Ray2D";
    using Storage = haylen::math::Ray2D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Ray3D> {
    static constexpr const char* kName = "haylen.Ray3D";
    using Storage = haylen::math::Ray3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Segment3D> {
    static constexpr const char* kName = "haylen.Segment3D";
    using Storage = haylen::math::Segment3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Box3D> {
    static constexpr const char* kName = "haylen.Box3D";
    using Storage = haylen::math::Box3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Sphere3D> {
    static constexpr const char* kName = "haylen.Sphere3D";
    using Storage = haylen::math::Sphere3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Obb3D> {
    static constexpr const char* kName = "haylen.Obb3D";
    using Storage = haylen::math::Obb3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Capsule3D> {
    static constexpr const char* kName = "haylen.Capsule3D";
    using Storage = haylen::math::Capsule3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Triangle3D> {
    static constexpr const char* kName = "haylen.Triangle3D";
    using Storage = haylen::math::Triangle3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Frustum3D> {
    static constexpr const char* kName = "haylen.Frustum3D";
    using Storage = haylen::math::Frustum3D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Rect2D> {
    static constexpr const char* kName = "haylen.Rect2D";
    using Storage = haylen::math::Rect2D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Color> {
    static constexpr const char* kName = "haylen.Color";
    using Storage = haylen::math::Color;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Transform2D> {
    static constexpr const char* kName = "haylen.Transform2D";
    using Storage = haylen::math::Transform2D;
    static constexpr bool kPlain = true;
};

template <> struct Type<haylen::math::Random> {
    static constexpr const char* kName = "haylen.Random";
    using Storage = haylen::math::Random;
};

template <> struct Type<haylen::math::Noise2D> {
    static constexpr const char* kName = "haylen.Noise2D";
    using Storage = haylen::math::Noise2D;
};

template <> struct Type<haylen::math::EasingCurve> {
    static constexpr const char* kName = "haylen.EasingCurve";
    using Storage = haylen::math::EasingCurve;
};

template <> struct Type<haylen::graphics::Buffer> {
    static constexpr const char* kName = "haylen.Buffer";
    using Storage = haylen::graphics::Buffer;
};

template <> struct Type<haylen::graphics::Texture> {
    static constexpr const char* kName = "haylen.Texture";
    using Storage = haylen::graphics::Texture;
};

template <> struct Type<haylen::graphics::RenderTarget> {
    static constexpr const char* kName = "haylen.RenderTarget";
    using Storage = haylen::graphics::RenderTarget;
};

template <> struct Type<haylen::graphics::Shader> {
    static constexpr const char* kName = "haylen.Shader";
    using Storage = haylen::graphics::Shader;
};

template <> struct Type<haylen::graphics::VectorImage> {
    static constexpr const char* kName = "haylen.VectorImage";
    using Storage = haylen::graphics::VectorImage;
};

template <> struct Type<haylen::text::Font> {
    static constexpr const char* kName = "haylen.Font";
    using Storage = std::shared_ptr<haylen::text::Font>;
};

template <> struct Type<haylen::audio::Sound> {
    static constexpr const char* kName = "haylen.Sound";
    using Storage = haylen::audio::Sound;
};

template <> struct Type<haylen::core::Connection> {
    static constexpr const char* kName = "haylen.Connection";
    using Storage = haylen::core::Connection;
};

// Vectors accept a `Vec2` or a table with `x` and `y` fields or the two values in order.
template <> struct Converter<haylen::math::Vec2> {
    static void push(lua_State* L, haylen::math::Vec2 value) {
        Userdata::emplace<haylen::math::Vec2>(L, value);
    }
    static haylen::math::Vec2 read(lua_State* L, int index);

    // A table with a third component is no `Vec2`, so a value that takes either vector tells a table of a point in 3D from one in 2D.
    static bool is(lua_State* L, int index);
};

// Vectors accept a `Vec3` or a table with `x`, `y` and `z` fields or the three values in order.
template <> struct Converter<haylen::math::Vec3> {
    static void push(lua_State* L, haylen::math::Vec3 value) {
        Userdata::emplace<haylen::math::Vec3>(L, value);
    }
    static haylen::math::Vec3 read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Points in 64 bits accept a `DVec3`, a `Vec3` or a table with `x`, `y` and `z` fields or the three values in order, whose numbers keep every bit that Lua holds.
template <> struct Converter<haylen::math::DVec3> {
    static void push(lua_State* L, haylen::math::DVec3 value) {
        Userdata::emplace<haylen::math::DVec3>(L, value);
    }
    static haylen::math::DVec3 read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Vectors accept a `Vec4` or a table with `x`, `y`, `z` and `w` fields or the four values in order.
template <> struct Converter<haylen::math::Vec4> {
    static void push(lua_State* L, haylen::math::Vec4 value) {
        Userdata::emplace<haylen::math::Vec4>(L, value);
    }
    static haylen::math::Vec4 read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Matrices accept a `Mat3` or a table of its nine numbers by columns.
template <> struct Converter<haylen::math::Mat3> {
    static void push(lua_State* L, const haylen::math::Mat3& value) {
        Userdata::emplace<haylen::math::Mat3>(L, value);
    }
    static haylen::math::Mat3 read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Matrices accept a `Mat4` or a table of its sixteen numbers by columns.
template <> struct Converter<haylen::math::Mat4> {
    static void push(lua_State* L, const haylen::math::Mat4& value) {
        Userdata::emplace<haylen::math::Mat4>(L, value);
    }
    static haylen::math::Mat4 read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Rotations accept a `Quat` or a table with `x`, `y`, `z` and `w` fields or the four values in order, which hold a quaternion of length one.
template <> struct Converter<haylen::math::Quat> {
    static void push(lua_State* L, haylen::math::Quat value) {
        Userdata::emplace<haylen::math::Quat>(L, value);
    }
    static haylen::math::Quat read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Planes accept a `Plane3D` or a table with `normal` and `distance` fields or the two values in order, whose normal the converter scales to a length of one.
template <> struct Converter<haylen::math::Plane3D> {
    static void push(lua_State* L, const haylen::math::Plane3D& value) {
        Userdata::emplace<haylen::math::Plane3D>(L, value);
    }
    static haylen::math::Plane3D read(lua_State* L, int index);
};

// Rectangles accept a `Rect2D` or a table with `x`, `y`, `width` and `height` fields or the same four values in order.
template <> struct Converter<haylen::math::Rect2D> {
    static void push(lua_State* L, haylen::math::Rect2D value) {
        Userdata::emplace<haylen::math::Rect2D>(L, value);
    }
    static haylen::math::Rect2D read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Colors accept a `Color`, a `#RRGGBB` or `#AARRGGBB` string, or a table with `r`, `g`, `b` and optional `a` fields or the same values in order.
template <> struct Converter<haylen::math::Color> {
    static void push(lua_State* L, haylen::math::Color value) {
        Userdata::emplace<haylen::math::Color>(L, value);
    }
    static haylen::math::Color read(lua_State* L, int index);
    static bool is(lua_State* L, int index);
};

// Circles accept a `Circle2D`, a table with `center` and `radius` fields or the same two values in order.
template <> struct Converter<haylen::math::Circle2D> {
    static void push(lua_State* L, const haylen::math::Circle2D& value);
    static haylen::math::Circle2D read(lua_State* L, int index);
    // A `Circle2D` is a circle, and a table counts as one when it has a `radius` field or holds exactly two values in order.
    static bool is(lua_State* L, int index);
};

// Segments accept a `Segment2D`, a table with `start` and `end` fields or the two points in order.
template <> struct Converter<haylen::math::Segment2D> {
    static void push(lua_State* L, const haylen::math::Segment2D& value);
    static haylen::math::Segment2D read(lua_State* L, int index);
};

// Insets accept one number for every side, or a table with `left`, `top`, `right` and `bottom` fields or the same four values in order, and push as a table with the four fields.
template <> struct Converter<haylen::math::Insets> {
    static void push(lua_State* L, const haylen::math::Insets& value);
    static haylen::math::Insets read(lua_State* L, int index);
};

// Easing curves accept the name of a standard curve such as `quadOut` or of a curve that `tween.addEasing` added, a function of the progress that returns the eased progress, an `EasingCurve` value, or a table: `{curve = 'backOut', overshoot = 3}`, `{curve = 'elasticOut', amplitude = 1.5, period = 0.4}`, `{steps = 4, position = 'end'}`, `{cubicBezier = {x1, y1, x2, y2}}` or `{points = {{x, y}, ...}}`, where `points` can also be plain numbers spread evenly from 0 to 1. They push back in the same forms, and a curve made from a function pushes as an `EasingCurve` value that Lua calls like the function.
template <> struct Converter<haylen::math::EasingCurve> {
    static void push(lua_State* L, const haylen::math::EasingCurve& value);
    static haylen::math::EasingCurve read(lua_State* L, int index);

    // Returns the standard curve or the curve added to the easings of the engine with the name at index.
    static haylen::math::EasingCurve readName(lua_State* L, int index);

    // Makes a curve of the function at index, held through the owner at the owner index like the listeners of an owner, or strongly with an owner index of 0. A curve whose owner is gone returns its progress unchanged.
    static haylen::math::EasingCurve readFunction(lua_State* L, int index, int owner);
};

// Ranges accept one number for both ends or a `{min, max}` pair, and push as a `{min, max}` pair.
template <> struct Converter<haylen::math::FloatRange> {
    static void push(lua_State* L, haylen::math::FloatRange value);
    static haylen::math::FloatRange read(lua_State* L, int index);
};

// A listener of audio accepts a table with `position`, `forward`, `up` and `velocity`, each a `Vec3` or what a `Vec3` accepts, where the keys it leaves out take the defaults of `audio::Listener`, and pushes as a table with the four fields.
template <> struct Converter<haylen::audio::Listener> {
    static constexpr std::array<std::string_view, 4> kFields{"position", "forward", "up", "velocity"};

    static void push(lua_State* L, const haylen::audio::Listener& value);
    static haylen::audio::Listener read(lua_State* L, int index);
};

} // namespace haylen::lua
