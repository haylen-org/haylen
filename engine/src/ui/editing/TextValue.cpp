#include "haylen/ui/editing/TextValue.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <stdexcept>

#include "core/VariantJson.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/PropertyReader.hpp"

namespace haylen::ui {

void TextValue::formatNumber(const core::Json& value, std::string& out) {
    const double number = value.get<double>();
    if (std::trunc(number) != number || std::abs(number) >= 1e15) {
        out = value.dump();
        return;
    }

    std::array<char, 24> digits{};
    const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), static_cast<long long>(number));
    out.assign(digits.data(), written.ptr);
}

TextValue TextValue::fromJson(const core::Json& value, std::string_view context) {
    TextValue text;
    read(value, context, text);
    return text;
}

void TextValue::read(const core::Json& value, std::string_view context, TextValue& out) {
    if (value.is_string()) {
        out.literal.assign(value.get_ref<const std::string&>());
        out.key.clear();
        out.arguments = {};
        out.translation.revision = 0;
        return;
    }

    if (value.is_number()) {
        formatNumber(value, out.literal);
        out.key.clear();
        out.arguments = {};
        out.translation.revision = 0;
        return;
    }

    if (value.is_object()) {
        core::JsonValidator::requireKnownKeys(value, {"key", "arguments"}, "\"" + std::string(context) + "\"");
        const auto keyField = value.find("key");
        const auto argumentsField = value.find("arguments");
        if (keyField == value.end() || !keyField->is_string() || keyField->get_ref<const std::string&>().empty() || (argumentsField != value.end() && !argumentsField->is_object())) {
            throw std::invalid_argument(PropertyReader::describeProperty(context) + " needs a translation key and an optional \"arguments\" object.");
        }

        out.literal.clear();
        out.key.assign(keyField->get_ref<const std::string&>());
        out.arguments = argumentsField != value.end() ? core::VariantJson::fromJson(*argumentsField) : core::Variant();
        out.translation.revision = 0;
        return;
    }

    throw std::invalid_argument(PropertyReader::describeProperty(context) + " must be text, a number or a translation such as \"{key = 'menu.play'}\".");
}

} // namespace haylen::ui
