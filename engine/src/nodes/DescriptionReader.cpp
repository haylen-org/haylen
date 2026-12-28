#include "nodes/DescriptionReader.hpp"

#include <cmath>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::nodes {

std::string DescriptionReader::describe(std::string_view path, std::string_view key) {
    return "The key \"" + std::string(key) + "\" of the node \"" + std::string(path) + "\"";
}

std::string DescriptionReader::pathOf(const core::Json& description, const std::string& parent) {
    const auto name = description.is_object() ? description.find("name") : description.end();
    const std::string own = description.is_object() && name != description.end() && name->is_string() ? name->get<std::string>() : std::string();
    return parent.empty() ? own : parent + "/" + own;
}

float DescriptionReader::toFloat(const core::Json& value, std::string_view key, std::string_view path) {
    if (!core::JsonNumber::fitsFloat(value.get<double>())) {
        throw std::invalid_argument(std::format("{} holds {:.14g}, while the engine holds finite numbers of 32 bits.", describe(path, key), value.get<double>()));
    }

    return core::JsonNumber::toFloat(value);
}

float DescriptionReader::number(const core::Json& description, std::string_view key, float fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_number()) {
        throw std::invalid_argument(describe(path, key) + " must be a number.");
    }

    return toFloat(*found, key, path);
}

int DescriptionReader::integer(const core::Json& description, std::string_view key, int fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    const std::optional<std::int64_t> number = core::JsonNumber::toWhole(*found);
    if (!number || !std::in_range<int>(*number)) {
        throw std::invalid_argument(describe(path, key) + " must be an integer from -2147483648 to 2147483647.");
    }

    return static_cast<int>(*number);
}

std::uint32_t DescriptionReader::mask(const core::Json& description, std::string_view key, std::uint32_t fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    const std::optional<std::int64_t> number = core::JsonNumber::toWhole(*found);
    if (!number || !std::in_range<std::uint32_t>(*number)) {
        throw std::invalid_argument(describe(path, key) + " must be an integer from 0 to 4294967295.");
    }

    return static_cast<std::uint32_t>(*number);
}

bool DescriptionReader::flag(const core::Json& description, std::string_view key, bool fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_boolean()) {
        throw std::invalid_argument(describe(path, key) + " must be true or false.");
    }

    return found->get<bool>();
}

math::Color DescriptionReader::color(const core::Json& description, std::string_view key, math::Color fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    const std::optional<math::Color> parsed = found->is_string() ? math::Color::parse(found->get<std::string>()) : std::nullopt;
    if (!parsed) {
        throw std::invalid_argument(describe(path, key) + " must be a color such as \"#FFFFFFFF\".");
    }

    return *parsed;
}

math::Vec3 DescriptionReader::vec3(const core::Json& description, std::string_view key, math::Vec3 fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_array() || found->size() != 3 || !(*found)[0].is_number() || !(*found)[1].is_number() || !(*found)[2].is_number()) {
        throw std::invalid_argument(describe(path, key) + " must be a list of three numbers.");
    }

    return {toFloat((*found)[0], key, path), toFloat((*found)[1], key, path), toFloat((*found)[2], key, path)};
}

math::Quat DescriptionReader::quat(const core::Json& description, std::string_view key, math::Quat fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_array() || found->size() != 4 || !(*found)[0].is_number() || !(*found)[1].is_number() || !(*found)[2].is_number() || !(*found)[3].is_number()) {
        throw std::invalid_argument(describe(path, key) + " must be a list of four numbers, x, y, z and w.");
    }

    const math::Quat rotation{toFloat((*found)[0], key, path), toFloat((*found)[1], key, path), toFloat((*found)[2], key, path), toFloat((*found)[3], key, path)};
    const float length = rotation.getLengthSquared();
    if (length == 0.0F || !std::isfinite(length)) {
        throw std::invalid_argument(describe(path, key) + " must be a rotation with a length.");
    }

    // A rotation that a save wrote is as close to one as its floats get, and dividing it again would move its last bits with every load.
    constexpr float kRounding = 4.0F * std::numeric_limits<float>::epsilon();
    return std::abs(length - 1.0F) <= kRounding ? rotation : rotation.getNormalized();
}

} // namespace haylen::nodes
