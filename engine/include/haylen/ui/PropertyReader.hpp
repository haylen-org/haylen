#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/DirectionalInsets.hpp"

namespace haylen::ui {

// Reads the properties of one component and remembers the keys it used, so an unknown key or a value of the wrong type is reported with the component kind and the key. Every read names what a change of its property invalidates, and the reader gathers it for the properties it found, so a change marks only what it affects.
class PropertyReader final {
  public:
    // The kind name is a view of a name that outlives the reader, such as the name of a kind description. The reader records views of the keys it used in the storage that its owner keeps and empties it as it ends, so reading again allocates nothing once that storage has room.
    PropertyReader(const core::Json& values, std::string_view componentKind, std::vector<std::string_view>& usedKeys);

    // A reader of one property that tools changed through the type registry, such as a tween, which takes no values and answers `has` for that property alone, so a node settles the change as it settles the properties of a set.
    PropertyReader(std::string_view componentKind, std::string_view changedProperty) noexcept;

    PropertyReader(const PropertyReader&) = delete;
    PropertyReader& operator=(const PropertyReader&) = delete;
    ~PropertyReader();

    // Lua turns an empty table into an empty JSON object, so a list property accepts an empty object as an empty list.
    [[nodiscard]] static bool isList(const core::Json& value) noexcept;

    [[nodiscard]] bool has(std::string_view key) const;
    [[nodiscard]] const core::Json* take(std::string_view key, Invalidation what);

    // What the properties that the reads found invalidate together.
    [[nodiscard]] Invalidation getInvalidation() const noexcept {
        return invalidation;
    }

    void read(std::string_view key, Invalidation what, bool& out);
    void read(std::string_view key, Invalidation what, std::string& out);
    void read(std::string_view key, Invalidation what, float& out, float minimum = std::numeric_limits<float>::lowest(), float maximum = std::numeric_limits<float>::max());
    void read(std::string_view key, Invalidation what, double& out, double minimum = std::numeric_limits<double>::lowest(), double maximum = std::numeric_limits<double>::max());
    void read(std::string_view key, Invalidation what, int& out, int minimum = std::numeric_limits<int>::min(), int maximum = std::numeric_limits<int>::max());
    void read(std::string_view key, Invalidation what, std::optional<int>& out, int minimum = std::numeric_limits<int>::min(), int maximum = std::numeric_limits<int>::max());
    void read(std::string_view key, Invalidation what, std::optional<float>& out, float minimum = std::numeric_limits<float>::lowest(), float maximum = std::numeric_limits<float>::max());
    void read(std::string_view key, Invalidation what, math::Color& out);
    void read(std::string_view key, Invalidation what, std::optional<math::Color>& out);
    void read(std::string_view key, Invalidation what, TextValue& out);
    // Whether the sides of a margin, a padding or an inset take negative distances.
    enum class Sign : std::uint8_t {
        NonNegative,
        Any,
    };

    // Reads one number for every side, two for the vertical and the horizontal sides, four from the top clockwise, or an object of the sides it sets: `top`, `bottom`, `left` and `right`, or `start` and `end` in place of `left` and `right`, and `horizontal` and `vertical`, which a side of their own overrides.
    void read(std::string_view key, Invalidation what, DirectionalInsets& out, Sign sign = Sign::NonNegative);
    void read(std::string_view key, Invalidation what, std::optional<Theme::Color>& out);

    // Reads a text gradient as `{colors = {...}}` or `{stops = {{offset, color}, ...}}` with an optional `angle`.
    void read(std::string_view key, Invalidation what, std::optional<text::Gradient>& out);

    // Reads a string that must be one of the names of the `core::EnumNames` of the enum, storing the matching value, held by a value or by an optional one that a missing property leaves as it is.
    template <typename T, typename Member> void readChoice(std::string_view key, Invalidation what, Member& out) {
        static constexpr auto kEvery = core::EnumNames<T>::values();
        readChoice<T>(key, what, out, std::span<const T>(kEvery));
    }

    // Reads a string that must be the name of one of the allowed values, storing that value.
    template <typename T> void readChoice(std::string_view key, Invalidation what, T& out, std::span<const T> allowed) {
        const core::Json* value = take(key, what);
        if (value == nullptr) {
            return;
        }

        const std::optional<T> choice = value->is_string() ? core::EnumNames<T>::fromName(value->get_ref<const std::string&>()) : std::nullopt;
        if (!choice || std::ranges::find(allowed, *choice) == allowed.end()) {
            failChoice<T>(key, allowed);
        }

        out = *choice;
    }

    // Reads a string that must be the name of one of the allowed values into an optional value, which a missing property leaves as it is.
    template <typename T> void readChoice(std::string_view key, Invalidation what, std::optional<T>& out, std::span<const T> allowed) {
        if (!has(key)) {
            return;
        }

        T value = allowed.front();
        readChoice<T>(key, what, value, allowed);
        out = value;
    }

    // A length is a non-negative number or `auto`, which lets the content decide.
    void readLength(std::string_view key, Invalidation what, std::optional<float>& out);

    // Throws for the first property no read asked for.
    void finish() const;

    [[noreturn]] void fail(std::string_view key, std::string_view problem) const;

    // Throws for the first key of the table of a property that the property does not take.
    void requireKeys(std::string_view key, const core::Json& value, std::initializer_list<std::string_view> known) const;

    // Names the values a number may take, such as `must be from 0 to 1`, leaving out a maximum that only marks the limit of its type.
    template <typename Number> [[nodiscard]] static std::string describeRange(Number minimum, Number maximum);
    [[nodiscard]] static std::string describeNumber(double number);

    // The bounds from here on, which no property needs, read shorter with an exponent.
    static constexpr double kLongestDigits = 1.0e15;

    // Names a property as `kind.key`, such as `list.items`, which `describeProperty` turns into the start of a message.
    [[nodiscard]] std::string getQualifiedName(std::string_view key) const;

    // Starts a message about the property at a path such as `button.style.padding` with `The property "style.padding" of a "button"`.
    [[nodiscard]] static std::string describeProperty(std::string_view path);

    // Names the property at a path without the article that starts a sentence, such as `property "style.padding" of a "button"`.
    [[nodiscard]] static std::string nameProperty(std::string_view path);

    // Names a component kind with its article, such as `a "button"` or `an "image"`.
    [[nodiscard]] static std::string describeKind(std::string_view componentKind);

  private:
    [[nodiscard]] DirectionalInsets readSides(std::string_view key, const core::Json& sides, Sign sign) const;
    [[nodiscard]] static bool isSide(float side, Sign sign) noexcept;

    template <typename T> [[noreturn]] void failChoice(std::string_view key, std::span<const T> allowed) const {
        std::string names;
        for (std::size_t index = 0; index < allowed.size(); ++index) {
            names += index == 0 ? "" : (index + 1 == allowed.size() ? " or " : ", ");
            names += "\"" + std::string(core::EnumNames<T>::name(allowed[index])) + "\"";
        }

        fail(key, "must be " + names);
    }

    // The values of a reader of one changed property, which holds none.
    [[nodiscard]] static const core::Json& getNoValues() noexcept;

    // Keys the GUI reads itself, so components never see them as unknown properties.
    static constexpr std::array<std::string_view, 3> kStructuralKeys{"kind", "id", "children"};

    const core::Json& properties;
    std::string_view kind;
    std::string_view changed;
    // Null for the reader of one changed property, which holds no values to use.
    std::vector<std::string_view>* used = nullptr;
    Invalidation invalidation;
};

} // namespace haylen::ui
