#include "haylen/core/JsonReader.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::core {

JsonReader::JsonReader(const Json& root, std::string_view name) : value(&root), document(name) {}

JsonReader::JsonReader(const Json& item, std::string documentName, std::string itemPath, bool fromFile) : value(&item), document(std::move(documentName)), path(std::move(itemPath)), file(fromFile) {}

JsonReader JsonReader::fromSubject(const Json& root, std::string subject) {
    return {root, std::move(subject), "", false};
}

JsonReader JsonReader::fromSection(const Json& section, std::string_view file, std::string_view key) {
    return {section, std::string(file), std::string(key), true};
}

JsonReader JsonReader::fromTable(const Json& root, std::string_view function) {
    return fromSubject(root, "table of \"" + std::string(function) + "\"");
}

Json JsonReader::parse(std::string_view text, std::string_view name) {
    return JsonValidator::parse(text, name);
}

Json JsonReader::parseSubject(std::string_view text, std::string_view subject) {
    try {
        return Json::parse(text);
    } catch (const Json::exception& failure) {
        throw std::invalid_argument(JsonValidator::describe(failure, text, "The " + std::string(subject)));
    }
}

const JsonReader& JsonReader::requireObject(std::initializer_list<std::string_view> known) const {
    return requireObject(std::span(known.begin(), known.size()));
}

const JsonReader& JsonReader::requireObject(std::span<const std::string_view> known) const {
    requireObject();
    for (const auto& [key, item] : value->items()) {
        if (std::ranges::find(known, key) != known.end()) {
            continue;
        }

        if (known.size() > kListedKeys) {
            failUnknownKey(key);
        }

        std::string choices;
        std::size_t index = 0;
        for (const std::string_view name : known) {
            choices += joiner(index++, known.size()) + "\"" + std::string(name) + "\"";
        }

        throw std::invalid_argument(describeSubject() + " has the unknown key \"" + key + "\". It takes " + choices + ".");
    }

    return *this;
}

const JsonReader& JsonReader::requireObject() const {
    if (!value->is_object()) {
        fail("an object");
    }

    return *this;
}

const JsonReader& JsonReader::requireList() const {
    if (!value->is_array()) {
        fail("a list");
    }

    return *this;
}

JsonReader JsonReader::at(std::string_view key) const {
    std::optional<JsonReader> found = find(key);
    if (!found) {
        throw std::invalid_argument(describeDocument() + " lacks the key \"" + joinPath(key) + "\".");
    }

    return std::move(*found);
}

std::optional<JsonReader> JsonReader::find(std::string_view key) const {
    requireObject();
    const auto found = value->find(key);
    if (found == value->end()) {
        return std::nullopt;
    }

    return JsonReader(*found, document, joinPath(key), file);
}

JsonReader JsonReader::section(std::string_view key) const {
    static const Json& empty = *new const Json(Json::object());
    std::optional<JsonReader> found = find(key);
    if (!found) {
        return {empty, document, joinPath(key), file};
    }

    found->requireObject();
    return std::move(*found);
}

JsonReader JsonReader::item(std::size_t index) const {
    requireList();
    if (index >= value->size()) {
        throw std::invalid_argument(describeSubject() + " holds " + std::to_string(value->size()) + " items, so it has no item " + std::to_string(index) + ".");
    }

    return {(*value)[index], document, path + "[" + std::to_string(index) + "]", file};
}

std::size_t JsonReader::size() const {
    if (!value->is_array() && !value->is_object()) {
        fail("a list or an object");
    }

    return value->size();
}

double JsonReader::readNumber() const {
    if (!value->is_number() || !std::isfinite(value->get<double>())) {
        fail("a number");
    }

    return value->get<double>();
}

float JsonReader::readFloat() const {
    const double number = readNumber();
    if (std::abs(number) > static_cast<double>(std::numeric_limits<float>::max())) {
        fail("a number of the range of a float");
    }

    return JsonNumber::toFloat(*value);
}

float JsonReader::readFloat(float minimum, float maximum) const {
    const float number = readFloat();
    if (number >= minimum && number <= maximum) {
        return number;
    }

    if (maximum == std::numeric_limits<float>::max()) {
        fail(std::format("a number of {} or more", minimum));
    }

    fail(std::format("a number from {} to {}", minimum, maximum));
}

// A whole number may be written with a fraction of zero, such as `3.0`, as the numbers that other tools write often are.
std::int64_t JsonReader::readInteger() const {
    if (value->is_number_unsigned() && value->get<std::uint64_t>() > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        fail("a whole number that fits in 64 bits");
    }

    if (value->is_number_integer()) {
        return value->get<std::int64_t>();
    }

    if (!value->is_number_float() || std::trunc(value->get<double>()) != value->get<double>() || std::abs(value->get<double>()) >= 0x1p63) {
        fail("a whole number");
    }

    return static_cast<std::int64_t>(value->get<double>());
}

bool JsonReader::readBool() const {
    if (!value->is_boolean()) {
        fail("true or false");
    }

    return value->get<bool>();
}

bool JsonReader::isText() const noexcept {
    return value->is_string();
}

std::string JsonReader::readText() const {
    if (!isText()) {
        fail("a text");
    }

    return value->get<std::string>();
}

double JsonReader::readNumber(std::string_view key, double fallback) const {
    const std::optional<JsonReader> found = find(key);
    return found ? found->readNumber() : fallback;
}

float JsonReader::readFloat(std::string_view key, float fallback) const {
    const std::optional<JsonReader> found = find(key);
    return found ? found->readFloat() : fallback;
}

std::int64_t JsonReader::readInteger(std::string_view key, std::int64_t fallback) const {
    const std::optional<JsonReader> found = find(key);
    return found ? found->readInteger() : fallback;
}

bool JsonReader::readBool(std::string_view key, bool fallback) const {
    const std::optional<JsonReader> found = find(key);
    return found ? found->readBool() : fallback;
}

std::string JsonReader::readText(std::string_view key, std::string_view fallback) const {
    const std::optional<JsonReader> found = find(key);
    return found ? found->readText() : std::string(fallback);
}

math::Color JsonReader::readColor() const {
    const std::optional<math::Color> color = value->is_string() ? math::Color::parse(value->get<std::string>()) : std::nullopt;
    if (!color) {
        fail("a color such as \"#RRGGBB\" or \"#AARRGGBB\"");
    }

    return *color;
}

math::Vec2 JsonReader::readVec2() const {
    if (!value->is_array() || value->size() != 2) {
        fail("a list of two numbers");
    }

    return {item(0).readFloat(), item(1).readFloat()};
}

math::Vec3 JsonReader::readVec3() const {
    if (!value->is_array() || value->size() != 3) {
        fail("a list of three numbers");
    }

    return {item(0).readFloat(), item(1).readFloat(), item(2).readFloat()};
}

void JsonReader::fail(std::string_view needs) const {
    throw std::invalid_argument(describeSubject() + " needs " + std::string(needs) + ", not " + JsonValidator::quote(*value) + ".");
}

void JsonReader::failBecause(std::string_view reason) const {
    throw std::invalid_argument(describeSubject() + " " + std::string(reason));
}

void JsonReader::failUnknownKey(std::string_view key) const {
    throw std::invalid_argument(describeSubject() + " has the unknown key \"" + std::string(key) + "\".");
}

std::string JsonReader::joiner(std::size_t index, std::size_t count) {
    if (index == 0) {
        return "";
    }

    return index + 1 == count ? " or " : ", ";
}

std::string JsonReader::describeSubject() const {
    if (path.empty()) {
        return describeDocument();
    }

    if (!file) {
        return "The key \"" + path + "\" of the " + document;
    }

    return "The key \"" + path + "\" of \"" + document + "\"";
}

std::string JsonReader::describeDocument() const {
    return file ? "The file \"" + document + "\"" : "The " + document;
}

std::string JsonReader::joinPath(std::string_view key) const {
    if (path.empty()) {
        return std::string(key);
    }

    return path + "." + std::string(key);
}

} // namespace haylen::core
