#include "haylen/graphics/TextureAssetOptions.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/graphics/UnsupportedError.hpp"

namespace haylen::graphics {

// The option `wrap` sets every axis, and the wraps of single axes replace it on their axes.
Texture::Options TextureAssetOptions::read(const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("Expected texture options to be a JSON object.");
    }

    for (const auto& [key, value] : options.items()) {
        if (std::ranges::find(kKeys, key) == kKeys.end()) {
            throw std::invalid_argument("Unknown option \"" + key + "\"." + core::SimilarName::ask(key, kKeys));
        }
    }

    Texture::Options result;
    result.filter = readFilter(options, "filter");
    result.minFilter = readFilter(options, "minFilter");
    result.mipFilter = readFilter(options, "mipFilter");

    if (options.contains("wrap")) {
        result.setWrap(readWrap(options.at("wrap"), "wrap"));
    }

    if (options.contains("wrapU")) {
        result.wrapU = readWrap(options.at("wrapU"), "wrapU");
    }

    if (options.contains("wrapV")) {
        result.wrapV = readWrap(options.at("wrapV"), "wrapV");
    }

    if (options.contains("wrapW")) {
        result.wrapW = readWrap(options.at("wrapW"), "wrapW");
    }

    if (options.contains("mipmaps")) {
        const core::Json& value = options.at("mipmaps");
        if (!value.is_boolean()) {
            throw std::invalid_argument("The texture option \"mipmaps\" must be true or false, not " + core::JsonValidator::quote(value) + ".");
        }

        result.mipmaps = value.get<bool>();
    }

    result.anisotropy = readAnisotropy(options);
    result.lodBias = readLevel(options, "lodBias", result.lodBias);
    result.minLod = readLevel(options, "minLod", result.minLod);
    result.maxLod = readLevel(options, "maxLod", result.maxLod);

    if (options.contains("borderColor")) {
        const core::Json& value = options.at("borderColor");
        const std::optional<Texture::BorderColor> color = value.is_string() ? core::EnumNames<Texture::BorderColor>::fromName(value.get<std::string>()) : std::nullopt;
        if (!color) {
            throw std::invalid_argument("The texture option \"borderColor\" must be \"transparentBlack\", \"opaqueBlack\" or \"opaqueWhite\", not " + core::JsonValidator::quote(value) + ".");
        }

        result.borderColor = *color;
    }

    if (options.contains("colorSpace")) {
        const core::Json& value = options.at("colorSpace");
        const std::optional<Texture::ColorSpace> space = value.is_string() ? core::EnumNames<Texture::ColorSpace>::fromName(value.get<std::string>()) : std::nullopt;
        if (!space) {
            throw std::invalid_argument("The texture option \"colorSpace\" must be \"srgb\", \"displayP3\" or \"linear\", not " + core::JsonValidator::quote(value) + ".");
        }

        result.colorSpace = *space;
    }

    return result;
}

std::optional<int> TextureAssetOptions::readAnisotropy(const core::Json& options) {
    const auto value = options.find("anisotropy");
    if (value == options.end()) {
        return std::nullopt;
    }

    const std::optional<std::int64_t> samples = core::JsonNumber::toWhole(*value);
    if (!samples || !std::in_range<int>(*samples)) {
        throw std::invalid_argument("The texture option \"anisotropy\" must be a whole number, not " + core::JsonValidator::quote(*value) + ".");
    }

    return static_cast<int>(*samples);
}

void TextureAssetOptions::checkAnisotropy(int anisotropy, int most) {
    if (anisotropy < 1 || anisotropy > most) {
        throw UnsupportedError(std::format("The texture option \"anisotropy\" takes from 1 to {} samples on this device, not {}.", most, anisotropy));
    }
}

core::Json TextureAssetOptions::write(Texture::Options options) {
    core::Json json = {
        {"wrapU", core::EnumNames<Texture::Wrap>::name(options.wrapU)}, {"wrapV", core::EnumNames<Texture::Wrap>::name(options.wrapV)}, {"wrapW", core::EnumNames<Texture::Wrap>::name(options.wrapW)}, {"lodBias", core::JsonNumber::fromFloat(options.lodBias)}, {"minLod", core::JsonNumber::fromFloat(options.minLod)}, {"maxLod", core::JsonNumber::fromFloat(options.maxLod)}, {"borderColor", core::EnumNames<Texture::BorderColor>::name(options.borderColor)},
    };
    if (options.filter) {
        json["filter"] = core::EnumNames<Texture::Filter>::name(*options.filter);
    }

    if (options.filter || options.minFilter || options.mipmaps) {
        json["mipmaps"] = options.hasMipmaps();
    }

    if (options.minFilter) {
        json["minFilter"] = core::EnumNames<Texture::Filter>::name(*options.minFilter);
    }

    if (options.mipFilter) {
        json["mipFilter"] = core::EnumNames<Texture::Filter>::name(*options.mipFilter);
    }

    if (options.anisotropy) {
        json["anisotropy"] = *options.anisotropy;
    }

    if (options.colorSpace) {
        json["colorSpace"] = core::EnumNames<Texture::ColorSpace>::name(*options.colorSpace);
    }

    return json;
}

core::Json TextureAssetOptions::pick(const core::Json& options) {
    core::Json picked = core::Json::object();
    for (const std::string_view key : kKeys) {
        if (const auto found = options.find(key); found != options.end()) {
            picked[std::string(key)] = *found;
        }
    }

    return picked;
}

std::optional<Texture::Filter> TextureAssetOptions::readFilter(const core::Json& options, const char* key) {
    if (!options.contains(key)) {
        return std::nullopt;
    }

    const core::Json& value = options.at(key);
    const std::optional<Texture::Filter> filter = value.is_string() ? core::EnumNames<Texture::Filter>::fromName(value.get<std::string>()) : std::nullopt;
    if (!filter) {
        throw std::invalid_argument(std::string("The texture option \"") + key + "\" must be \"nearest\", \"linear\" or \"pixelArt\", not " + core::JsonValidator::quote(value) + ".");
    }

    return filter;
}

Texture::Wrap TextureAssetOptions::readWrap(const core::Json& value, const char* key) {
    const std::optional<Texture::Wrap> wrap = value.is_string() ? core::EnumNames<Texture::Wrap>::fromName(value.get<std::string>()) : std::nullopt;
    if (!wrap) {
        throw std::invalid_argument(std::string("The texture option \"") + key + "\" must be \"clamp\", \"repeat\", \"mirror\" or \"border\", not " + core::JsonValidator::quote(value) + ".");
    }

    return *wrap;
}

float TextureAssetOptions::readLevel(const core::Json& options, const char* key, float fallback) {
    if (!options.contains(key)) {
        return fallback;
    }

    const core::Json& value = options.at(key);
    if (!value.is_number()) {
        throw std::invalid_argument(std::string("The texture option \"") + key + "\" must be a number, not " + core::JsonValidator::quote(value) + ".");
    }

    return value.get<float>();
}

} // namespace haylen::graphics
