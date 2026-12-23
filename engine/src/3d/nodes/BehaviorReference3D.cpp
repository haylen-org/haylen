#include "haylen/3d/nodes/BehaviorReference3D.hpp"

#include <charconv>
#include <format>
#include <iterator>
#include <limits>
#include <system_error>

namespace haylen::nodes3d {

bool BehaviorReference3D::appendTo(std::string& pointer) const {
    if (isNull() || pointer != getCollection()) {
        return false;
    }

    const std::uint64_t index = kind == Kind::Primitive ? id & 0xFFFFFFFFU : id;
    std::format_to(std::back_inserter(pointer), "{}", index);
    return true;
}

std::string BehaviorReference3D::toText() const {
    if (isNull()) {
        return "null";
    }

    std::string pointer = getCollection();
    static_cast<void>(appendTo(pointer));
    return pointer;
}

std::optional<BehaviorReference3D> BehaviorReference3D::fromText(std::string_view text) {
    if (text.empty() || text == "null") {
        return BehaviorReference3D{};
    }

    const std::size_t slash = text.rfind('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }

    const std::string_view collection = text.substr(0, slash + 1);
    const std::optional<std::uint64_t> index = readIndex(text.substr(slash + 1));
    if (!index) {
        return std::nullopt;
    }

    constexpr std::string_view kMeshes = "/meshes/";
    constexpr std::string_view kPrimitives = "/primitives/";
    if (collection.size() > kMeshes.size() + kPrimitives.size() && collection.starts_with(kMeshes) && collection.ends_with(kPrimitives)) {
        constexpr std::uint64_t kMost = std::numeric_limits<std::uint32_t>::max();
        const std::optional<std::uint64_t> mesh = readIndex(collection.substr(kMeshes.size(), collection.size() - kMeshes.size() - kPrimitives.size()));
        return mesh && *mesh <= kMost && *index <= kMost ? std::optional(fromPrimitive(static_cast<std::uint32_t>(*mesh), static_cast<std::uint32_t>(*index))) : std::nullopt;
    }

    for (const auto& [name, value] : core::EnumNames<Kind>::kNames) {
        const BehaviorReference3D reference{.kind = value, .id = *index};
        if (value != Kind::None && value != Kind::Primitive && reference.getCollection() == collection) {
            return reference;
        }
    }

    return std::nullopt;
}

std::optional<std::uint64_t> BehaviorReference3D::readIndex(std::string_view text) {
    std::uint64_t index = 0;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, index);
    const bool padded = text.size() > 1 && text.front() == '0';
    return error == std::errc() && last == end && !padded ? std::optional(index) : std::nullopt;
}

std::string BehaviorReference3D::getCollection() const {
    switch (kind) {
    case Kind::Node:
        return "/nodes/";
    case Kind::Mesh:
        return "/meshes/";
    case Kind::Primitive:
        return std::format("/meshes/{}/primitives/", id >> 32U);
    case Kind::Material:
        return "/materials/";
    case Kind::Camera:
        return "/cameras/";
    case Kind::Animation:
        return "/animations/";
    case Kind::Skin:
        return "/skins/";
    case Kind::Scene:
        return "/scenes/";
    case Kind::Light:
        return "/extensions/KHR_lights_punctual/lights/";
    case Kind::LightProfile:
        return "/extensions/EXT_lights_ies/lights/";
    case Kind::Environment:
        return "/extensions/EXT_lights_image_based/lights/";
    case Kind::Delay:
        return "/extensions/KHR_interactivity/delays/";
    case Kind::Event:
        return "/extensions/KHR_interactivity/events/";
    case Kind::None:
        break;
    }

    return {};
}

} // namespace haylen::nodes3d
