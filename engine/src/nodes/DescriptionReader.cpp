#include "nodes/DescriptionReader.hpp"

#include <cmath>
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

float DescriptionReader::number(const core::Json& description, std::string_view key, float fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_number()) {
        throw std::invalid_argument(describe(path, key) + " must be a number.");
    }

    return core::JsonNumber::toFloat(*found);
}

int DescriptionReader::integer(const core::Json& description, std::string_view key, int fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    const bool fits = found->is_number_unsigned() ? std::in_range<int>(found->get<std::uint64_t>()) : found->is_number_integer() && std::in_range<int>(found->get<std::int64_t>());
    if (!fits) {
        throw std::invalid_argument(describe(path, key) + " must be an integer from -2147483648 to 2147483647.");
    }

    return found->get<int>();
}

std::uint32_t DescriptionReader::mask(const core::Json& description, std::string_view key, std::uint32_t fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    const bool fits = found->is_number_unsigned() ? std::in_range<std::uint32_t>(found->get<std::uint64_t>()) : found->is_number_integer() && std::in_range<std::uint32_t>(found->get<std::int64_t>());
    if (!fits) {
        throw std::invalid_argument(describe(path, key) + " must be an integer from 0 to 4294967295.");
    }

    return found->get<std::uint32_t>();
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

    return {core::JsonNumber::toFloat((*found)[0]), core::JsonNumber::toFloat((*found)[1]), core::JsonNumber::toFloat((*found)[2])};
}

math::Quat DescriptionReader::quat(const core::Json& description, std::string_view key, math::Quat fallback, std::string_view path) {
    const auto found = description.find(key);
    if (found == description.end()) {
        return fallback;
    }

    if (!found->is_array() || found->size() != 4 || !(*found)[0].is_number() || !(*found)[1].is_number() || !(*found)[2].is_number() || !(*found)[3].is_number()) {
        throw std::invalid_argument(describe(path, key) + " must be a list of four numbers, x, y, z and w.");
    }

    const math::Quat rotation{core::JsonNumber::toFloat((*found)[0]), core::JsonNumber::toFloat((*found)[1]), core::JsonNumber::toFloat((*found)[2]), core::JsonNumber::toFloat((*found)[3])};
    const float length = rotation.getLengthSquared();
    if (length == 0.0F) {
        throw std::invalid_argument(describe(path, key) + " must be a rotation with a length.");
    }

    // A rotation that a save wrote is as close to one as its floats get, and dividing it again would move its last bits with every load.
    constexpr float kRounding = 4.0F * std::numeric_limits<float>::epsilon();
    return std::abs(length - 1.0F) <= kRounding ? rotation : rotation.getNormalized();
}

} // namespace haylen::nodes
