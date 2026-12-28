#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {

// Reads the values of a JSON document that configures the engine, such as `haylen.json`, a theme, a particle effect or a map, or of a table that a script hands a function of the engine, and refuses a value of the wrong type with one sentence that names the document, the key and what it needs, such as `The key "emitter.rate" of "effects/fire.json" needs a number, not "fast".`. A reader stands for one value of the document, and `at`, `find` and `item` give the reader of a key or an item, whose path grows from the path of its parent, with items as `layers[0]`. A mistake of syntax, which `parse` finds, names its line and column instead, since the values of a document keep no place in its text.
class JsonReader final {
  public:
    // A reader of the whole document, which must outlive the reader and every reader made from it. The name is how people know the document, such as its path in the package.
    JsonReader(const Json& root, std::string_view name);

    // A reader of a document that is no file, whose sentences name it by the subject, the words after `the`, such as `The key "menu.play" of the localization table of "pt-BR" from the catalog source "remote-texts.Server" needs a text, not 3.`.
    [[nodiscard]] static JsonReader fromSubject(const Json& root, std::string subject);

    // A reader of a section of a file that the engine keeps apart from the rest of the file, such as a section of `haylen.json` that a plugin reads, whose sentences name its keys under the section, such as `physics2d.subSteps`.
    [[nodiscard]] static JsonReader fromSection(const Json& section, std::string_view file, std::string_view key);

    // A reader of the table that a script hands the function, such as `assets.defineGroups`, whose subject is `table of "assets.defineGroups"`.
    [[nodiscard]] static JsonReader fromTable(const Json& root, std::string_view function);

    // Parses the text of the document as `JsonValidator::parse` does, so a mistake of syntax names the document with its line and column.
    [[nodiscard]] static Json parse(std::string_view text, std::string_view name);

    // Parses the text of a document that is no file, so a mistake of syntax names it by the subject of `fromSubject` with its line and column.
    [[nodiscard]] static Json parseSubject(std::string_view text, std::string_view subject);

    // A reader of a copy of the value, which names it as this one does and must not outlive the copy.
    [[nodiscard]] JsonReader over(const Json& copy) const;

    [[nodiscard]] const Json& getValue() const noexcept {
        return *value;
    }

    // The path of the value inside the document, such as `layers[0].name`, which is empty for the whole document.
    [[nodiscard]] const std::string& getPath() const noexcept {
        return path;
    }

    [[nodiscard]] bool isObject() const noexcept {
        return value->is_object();
    }

    [[nodiscard]] bool isList() const noexcept {
        return value->is_array();
    }

    // Requires an object whose keys are all among the known ones, and names the first unknown key with the keys that the object takes, when they are few enough to read in one sentence.
    const JsonReader& requireObject(std::span<const std::string_view> known) const;
    const JsonReader& requireObject(std::initializer_list<std::string_view> known) const;

    // Requires an object of any keys.
    const JsonReader& requireObject() const;
    const JsonReader& requireList() const;

    // The reader of a key of an object, which the document must hold.
    [[nodiscard]] JsonReader at(std::string_view key) const;

    // The reader of a key of an object, or nothing when the object lacks the key.
    [[nodiscard]] std::optional<JsonReader> find(std::string_view key) const;

    // The reader of an object at a key of an object, or of an empty object when the object lacks the key, for the sections of a document that may be left out.
    [[nodiscard]] JsonReader section(std::string_view key) const;

    // The reader of an item of a list, counted from 0.
    [[nodiscard]] JsonReader item(std::size_t index) const;

    // The number of items of a list or of keys of an object.
    [[nodiscard]] std::size_t size() const;

    [[nodiscard]] double readNumber() const;
    [[nodiscard]] float readFloat() const;
    [[nodiscard]] std::int64_t readInteger() const;
    [[nodiscard]] bool readBool() const;
    [[nodiscard]] std::string readText() const;

    // A number from the minimum to the maximum, which may be the largest float for a number without an upper bound.
    [[nodiscard]] float readFloat(float minimum, float maximum) const;

    // The value of a key of an object, or the fallback when the object lacks the key.
    [[nodiscard]] double readNumber(std::string_view key, double fallback) const;
    [[nodiscard]] float readFloat(std::string_view key, float fallback) const;
    [[nodiscard]] std::int64_t readInteger(std::string_view key, std::int64_t fallback) const;
    [[nodiscard]] bool readBool(std::string_view key, bool fallback) const;
    [[nodiscard]] std::string readText(std::string_view key, std::string_view fallback) const;

    // A color such as `#RRGGBB` or `#AARRGGBB`.
    [[nodiscard]] math::Color readColor() const;

    // A list of two or three numbers.
    [[nodiscard]] math::Vec2 readVec2() const;
    [[nodiscard]] math::Vec3 readVec3() const;

    // A rotation as a list of the four numbers of its quaternion, `x`, `y`, `z` and `w`, which need no length of 1.
    [[nodiscard]] math::Quat readQuat() const;

    // A whole number of at least 0.
    [[nodiscard]] std::size_t readCount() const;

    // A least and a most value, from a list of both or from one number that is both.
    [[nodiscard]] math::FloatRange readRange() const;
    [[nodiscard]] std::pair<std::size_t, std::size_t> readCountRange() const;

    // A curve in the forms that the easing of tweens takes, without functions: a name, `{"curve", "overshoot"}`, `{"curve", "amplitude", "period"}`, `{"steps", "position"}`, `{"cubicBezier"}` or `{"points"}`.
    [[nodiscard]] math::EasingCurve readCurve() const;

    // Reads every item of a list with the reader of one item.
    template <typename Item, typename Read> [[nodiscard]] std::vector<Item> readList(Read readItem) const {
        requireList();
        std::vector<Item> items;
        items.reserve(size());
        for (std::size_t index = 0; index < size(); ++index) {
            items.push_back(readItem(item(index)));
        }

        return items;
    }

    // A whole number that the type holds, so no number truncates or wraps.
    template <std::integral Whole> [[nodiscard]] Whole readWhole() const {
        const std::int64_t number = readInteger();
        if (!std::in_range<Whole>(number)) {
            fail("a whole number from " + std::to_string(std::numeric_limits<Whole>::min()) + " to " + std::to_string(std::numeric_limits<Whole>::max()));
        }

        return static_cast<Whole>(number);
    }

    // The whole number of a key of an object, or the fallback when the object lacks the key.
    template <std::integral Whole> [[nodiscard]] Whole readWhole(std::string_view key, Whole fallback) const {
        const std::optional<JsonReader> found = find(key);
        return found ? found->readWhole<Whole>() : fallback;
    }

    // Reads a key that the object may lack into the target, which keeps its value without the key, by the type of the target: a whole number that the type holds, a number, true or false, a text, a color, a list of two or three numbers, a rotation, a range, a curve or a name of an enum, which an optional target holds then.
    template <typename Value> void readInto(std::string_view key, Value& target) const {
        const std::optional<JsonReader> found = find(key);
        if (found) {
            target = found->read<Value>();
        }
    }

    // Reads the value as the type, with the readers that `readInto` names.
    template <typename Value> [[nodiscard]] Value read() const {
        if constexpr (IsOptional<Value>::value) {
            return read<typename Value::value_type>();
        } else if constexpr (std::is_same_v<Value, bool>) {
            return readBool();
        } else if constexpr (std::is_integral_v<Value>) {
            return readWhole<Value>();
        } else if constexpr (std::is_same_v<Value, float>) {
            return readFloat();
        } else if constexpr (std::is_same_v<Value, double>) {
            return readNumber();
        } else if constexpr (std::is_same_v<Value, std::string>) {
            return readText();
        } else if constexpr (std::is_same_v<Value, math::Color>) {
            return readColor();
        } else if constexpr (std::is_same_v<Value, math::Vec2>) {
            return readVec2();
        } else if constexpr (std::is_same_v<Value, math::Vec3>) {
            return readVec3();
        } else if constexpr (std::is_same_v<Value, math::Quat>) {
            return readQuat();
        } else if constexpr (std::is_same_v<Value, math::FloatRange>) {
            return readRange();
        } else if constexpr (std::is_same_v<Value, math::EasingCurve>) {
            return readCurve();
        } else {
            static_assert(NamedEnum<Value>, "A reader of JSON reads whole numbers, numbers, booleans, texts, colors, vectors, rotations, ranges, curves and named enums.");
            return readName<Value>();
        }
    }

    // A name of the enum, which `EnumNames` lists, besides the one value that the key does not take, if any. The message of any other value lists the names that the key takes.
    template <typename Enum> [[nodiscard]] Enum readName(std::optional<Enum> refused = std::nullopt) const {
        const std::optional<Enum> found = isText() ? EnumNames<Enum>::fromName(readText()) : std::nullopt;
        if (found && found != refused) {
            return *found;
        }

        std::vector<std::string_view> names;
        for (const auto& [name, named] : EnumNames<Enum>::kNames) {
            if (named != refused) {
                names.push_back(name);
            }
        }

        std::string choices;
        for (std::size_t index = 0; index < names.size(); ++index) {
            choices += joiner(index, names.size()) + "\"" + std::string(names[index]) + "\"";
        }

        fail(choices);
    }

    // Throws `std::invalid_argument` with the sentence that says what the value needs, such as `a number between 0 and 1`, and shows the value that was given.
    [[noreturn]] void fail(std::string_view needs) const;

    // Throws `std::invalid_argument` with the sentence that names the value followed by the reason, which ends the sentence and may add others, such as `nests deeper than 32 levels.`.
    [[noreturn]] void failBecause(std::string_view reason) const;

    // The value of the enum that a key of the object names, such as a font of a theme. A key that names none fails as an unknown key.
    template <NamedEnum Enum> [[nodiscard]] Enum readKeyName(std::string_view key) const {
        const std::optional<Enum> found = EnumNames<Enum>::fromName(key);
        if (!found) {
            failUnknownKey(key, SimilarName(key, EnumNames<Enum>::kNames, &EnumNames<Enum>::Entry::first));
        }

        return *found;
    }

    // Throws `std::invalid_argument` with the sentence that names a key that the object does not take and asks for the closest one that it takes.
    [[noreturn]] void failUnknownKey(std::string_view key, const SimilarName& similar) const;

  private:
    // The most keys that the sentence of an unknown key lists, beyond which a list would hide the key that was wrong.
    static constexpr std::size_t kListedKeys = 8;

    template <typename Value> struct IsOptional : std::false_type {};
    template <typename Value> struct IsOptional<std::optional<Value>> : std::true_type {};

    JsonReader(const Json& item, std::string documentName, std::string itemPath, bool fromFile);

    [[nodiscard]] bool isText() const noexcept;

    // The word that joins the item at index of a list of choices to the ones before it: nothing, a comma or `or`.
    [[nodiscard]] static std::string joiner(std::size_t index, std::size_t count);

    // Names the value at its path, or the whole document without one.
    [[nodiscard]] std::string describeSubject() const;
    [[nodiscard]] std::string describeDocument() const;
    [[nodiscard]] std::string joinPath(std::string_view key) const;

    const Json* value;
    std::string document;
    std::string path;

    // Whether the document is a file, which `document` names by its path, or a document that `document` names by its subject.
    bool file = true;
};

} // namespace haylen::core
