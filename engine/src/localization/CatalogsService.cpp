#include "localization/CatalogsService.hpp"

#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"

namespace haylen::localization {

std::string_view CatalogsService::getLanguage() noexcept {
    return catalog.getLanguage();
}

std::string_view CatalogsService::getFallback() noexcept {
    return catalog.getFallback();
}

void CatalogsService::setLanguage(std::string_view language) {
    try {
        catalog.setLanguage(language);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void CatalogsService::followSystem() noexcept {
    catalog.followSystem();
}

bool CatalogsService::has(std::string_view key) noexcept {
    return catalog.has(key);
}

std::string_view CatalogsService::getText(std::string_view key, const core::Variant& arguments) {
    const core::Json filled = toArguments(key, arguments);
    text.clear();
    try {
        catalog.appendText(text, key, filled);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return text;
}

core::Json CatalogsService::toArguments(std::string_view key, const core::Variant& arguments) {
    core::Json filled = core::Json::object();
    if (arguments.isNil()) {
        return filled;
    }

    if (arguments.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The arguments of the text \"{}\" are a map of their names, or null for none.", key));
    }

    const std::span<const std::string> names = arguments.getKeys();
    const std::span<const core::Variant> values = arguments.getValues();
    for (std::size_t index = 0; index < names.size(); ++index) {
        const core::Variant& value = values[index];
        switch (value.getKind()) {
        case core::Variant::Kind::Bool:
            filled[names[index]] = value.getBool();
            break;
        case core::Variant::Kind::Integer:
            filled[names[index]] = value.getInteger();
            break;
        case core::Variant::Kind::Number:
            filled[names[index]] = value.getNumber();
            break;
        case core::Variant::Kind::String:
            filled[names[index]] = value.getString();
            break;
        case core::Variant::Kind::Null:
        case core::Variant::Kind::Vec2:
        case core::Variant::Kind::Vec3:
        case core::Variant::Kind::Vec4:
        case core::Variant::Kind::Quat:
        case core::Variant::Kind::Color:
        case core::Variant::Kind::Object:
        case core::Variant::Kind::List:
        case core::Variant::Kind::Map:
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The argument \"{}\" of the text \"{}\" is no text, number or boolean.", names[index], key));
        }
    }

    return filled;
}

} // namespace haylen::localization
