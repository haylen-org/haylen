#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::ui {

// The editors that the engine gives every kind of value of the type registry and every value of a style: a toggle for a boolean, number fields for integers, numbers and vectors, with a slider beside a number that has a range, a text field for a string, a combo for an enum, a color field for a color, the paint, the sides, the corners, the shadow and the border of a style, and JSON text for any other value.
class BuiltInEditors final {
  public:
    static void addTo(PropertyEditors& editors);

  private:
    using Field = PropertyEditors::Field;
    using Kind = core::Variant::Kind;

    // The names of the components of the vectors, which the fields of their editors take.
    static constexpr std::array<std::string_view, 4> kAxes{"x", "y", "z", "w"};

    // The sides of an edge and the corners of a box in the order of the fields of their editors, from the top clockwise in the direction of the node, and the physical sides of an edge that names them.
    static constexpr std::array<std::string_view, 4> kSides{"top", "end", "bottom", "start"};
    static constexpr std::array<std::string_view, 4> kPhysicalSides{"top", "right", "bottom", "left"};
    static constexpr std::array<std::string_view, 4> kCorners{"topStart", "topEnd", "bottomEnd", "bottomStart"};
    static constexpr std::array<std::string_view, 4> kShadowNumbers{"x", "y", "blur", "spread"};
    static constexpr std::array<std::string_view, 3> kBorderStyles{"solid", "dashed", "dotted"};
    static constexpr std::array<std::string_view, 5> kBorderKeys{"width", "color", "style", "dash", "gap"};
    static constexpr std::array<std::string_view, 8> kEdgeKeys{"top", "bottom", "start", "end", "left", "right", "horizontal", "vertical"};
    static constexpr std::array<std::string_view, 6> kShadowKeys{"x", "y", "blur", "spread", "color", "inset"};

    // The decimals that number fields show.
    static constexpr int kIntegerDecimals = 0;
    static constexpr int kNumberDecimals = 3;
    static constexpr int kLengthDecimals = 1;

    static void addKinds(PropertyEditors& editors);
    static void addStyles(PropertyEditors& editors);

    [[nodiscard]] static core::Json makeRow(core::Json children);

    // Names one of several fields of an editor for screen readers after the part of the value that it edits.
    [[nodiscard]] static core::Json makeNamed(core::Json node, std::string_view field);
    [[nodiscard]] static core::Json makeNumberField(std::string_view field, int decimals);
    [[nodiscard]] static core::Json makeTextField(std::string_view field, std::string_view placeholder);

    // A text field for a text that may be no value yet, over the sentence that says what it takes.
    [[nodiscard]] static core::Json makeCheckedField(std::string_view field, std::string_view placeholder);

    [[nodiscard]] static std::size_t getAxisCount(Kind kind) noexcept;
    [[nodiscard]] static bool isNumber(const core::Variant& value) noexcept;
    [[nodiscard]] static bool isLength(const core::Variant& value) noexcept;
    [[nodiscard]] static bool hasOnlyKeys(const core::Variant& map, std::span<const std::string_view> keys);
    [[nodiscard]] static double requireNumber(const core::Json& value);
    [[nodiscard]] static const std::string& requireText(const core::Json& value);

    // The text of a value as people write it in a style, such as `8`, `space.medium` or `50%`, and the value that a text reads as: a number when it is one, and the text otherwise.
    [[nodiscard]] static std::string toText(const core::Variant& value);
    [[nodiscard]] static core::Variant fromText(std::string_view text);

    // Returns a map with the value of one key replaced, or removed for a null value, keeping the other entries.
    [[nodiscard]] static core::Variant replaceKey(const core::Variant& map, std::string_view key, const core::Variant& value);

    [[nodiscard]] static bool acceptsBool(const Field& field, const core::Variant& value);
    static void showBool(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readBool(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsInteger(const Field& field, const core::Variant& value);
    static void showInteger(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readInteger(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsNumber(const Field& field, const core::Variant& value);
    static void showNumber(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readNumber(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsString(const Field& field, const core::Variant& value);
    static void showString(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readString(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsChoice(const Field& field, const core::Variant& value);
    static void showChoice(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readChoice(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsColor(const Field& field, const core::Variant& value);
    static void showColor(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readColor(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsVector(const Field& field, const core::Variant& value);
    static void showVector(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readVector(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsPaint(const Field& field, const core::Variant& value);
    static void showPaint(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readPaint(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsEdges(const Field& field, const core::Variant& value);
    static void showEdges(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readEdges(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsCorners(const Field& field, const core::Variant& value);
    static void showCorners(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readCorners(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);
    [[nodiscard]] static bool isCorner(const core::Variant& corner);
    [[nodiscard]] static std::string toCornerText(const core::Variant& corner);
    [[nodiscard]] static core::Variant fromCornerText(std::string_view text);

    [[nodiscard]] static bool acceptsShadow(const Field& field, const core::Variant& value);
    static void showShadow(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readShadow(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    [[nodiscard]] static bool acceptsBorder(const Field& field, const core::Variant& value);
    static void showBorder(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readBorder(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);

    static void showText(const Field& field, const core::Variant& value, core::Json& fields);
    [[nodiscard]] static core::Variant readText(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value);
};

} // namespace haylen::ui
