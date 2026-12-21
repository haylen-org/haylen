#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {

// Reads the values of a JSON document that configures the engine, such as `haylen.json`, a theme, a particle effect or a map, and refuses a value of the wrong type with one sentence that names the document, the key and what it needs, such as `The key "emitter.rate" of "effects/fire.json" needs a number, not "fast".`. A reader stands for one value of the document, and `at`, `find` and `item` give the reader of a key or an item, whose path grows from the path of its parent, with items as `layers[0]`. A mistake of syntax, which `parse` finds, names its line and column instead, since the values of a document keep no place in its text.
class JsonReader final {
  public:
    // A reader of the whole document, which must outlive the reader and every reader made from it. The name is how people know the document, such as its path in the package.
    JsonReader(const Json& root, std::string_view name);

    // Parses the text of the document as `JsonValidator::parse` does, so a mistake of syntax names the document with its line and column.
    [[nodiscard]] static Json parse(std::string_view text, std::string_view name);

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

    // Requires an object whose keys are all among the known ones, and names the first unknown key with the keys that the object takes.
    const JsonReader& requireObject(std::span<const std::string_view> known) const;
    const JsonReader& requireObject(std::initializer_list<std::string_view> known) const;

    // Requires an object of any keys.
    const JsonReader& requireObject() const;
    const JsonReader& requireList() const;

    // The reader of a key of an object, which the document must hold.
    [[nodiscard]] JsonReader at(std::string_view key) const;

    // The reader of a key of an object, or nothing when the object lacks the key.
    [[nodiscard]] std::optional<JsonReader> find(std::string_view key) const;

    // The reader of an item of a list, counted from 0.
    [[nodiscard]] JsonReader item(std::size_t index) const;

    // The number of items of a list or of keys of an object.
    [[nodiscard]] std::size_t size() const;

    [[nodiscard]] double readNumber() const;
    [[nodiscard]] float readFloat() const;
    [[nodiscard]] std::int64_t readInteger() const;
    [[nodiscard]] bool readBool() const;
    [[nodiscard]] std::string readText() const;

    // A color such as `#RRGGBB` or `#AARRGGBB`.
    [[nodiscard]] math::Color readColor() const;

    // A list of two or three numbers.
    [[nodiscard]] math::Vec2 readVec2() const;
    [[nodiscard]] math::Vec3 readVec3() const;

    // A name of the enum, which `EnumNames` lists with the names it takes in the message of a wrong one.
    template <typename Enum> [[nodiscard]] Enum readName() const {
        const std::string name = readText();
        if (const std::optional<Enum> found = EnumNames<Enum>::fromName(name)) {
            return *found;
        }

        std::string choices;
        constexpr auto& kNames = EnumNames<Enum>::kNames;
        for (std::size_t index = 0; index < kNames.size(); ++index) {
            choices += joiner(index, kNames.size()) + "\"" + std::string(kNames[index].first) + "\"";
        }

        fail(choices);
    }

    // Throws `std::invalid_argument` with the sentence that says what the value needs, such as `a number between 0 and 1`, and shows the value that was given.
    [[noreturn]] void fail(std::string_view needs) const;

  private:
    JsonReader(const Json& item, std::string documentName, std::string itemPath);

    // The word that joins the item at index of a list of choices to the ones before it: nothing, a comma or `or`.
    [[nodiscard]] static std::string joiner(std::size_t index, std::size_t count);

    // Names the value at its path, or the whole document without one.
    [[nodiscard]] std::string describeSubject() const;
    [[nodiscard]] std::string joinPath(std::string_view key) const;

    const Json* value;
    std::string document;
    std::string path;
};

} // namespace haylen::core
