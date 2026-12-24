#include "3d/gltf/ObjectWriter3D.hpp"

#include <fast_float/fast_float.h>

#include <array>
#include <charconv>
#include <utility>

namespace haylen::gltf {

core::Json ObjectWriter3D::number(float value) {
    std::array<char, 32> digits{};
    const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    double shortest = 0.0;
    static_cast<void>(fast_float::from_chars(digits.data(), written.ptr, shortest));
    return static_cast<float>(shortest) == value ? shortest : static_cast<double>(value);
}

core::Json ObjectWriter3D::numbers(std::span<const float> values) {
    core::Json list = core::Json::array();
    for (const float value : values) {
        list.push_back(number(value));
    }

    return list;
}

core::Json ObjectWriter3D::numbers(math::Vec2 value) {
    return numbers(std::array{value.x, value.y});
}

core::Json ObjectWriter3D::numbers(math::Vec3 value) {
    return numbers(std::array{value.x, value.y, value.z});
}

core::Json ObjectWriter3D::numbers(math::Vec4 value) {
    return numbers(std::array{value.x, value.y, value.z, value.w});
}

core::Json ObjectWriter3D::numbers(const math::Quat& value) {
    return numbers(std::array{value.x, value.y, value.z, value.w});
}

void ObjectWriter3D::set(core::Json& object, std::string_view key, core::Json value, const core::Json& fallback) {
    if (value == fallback) {
        object.erase(key);
        return;
    }

    object[key] = std::move(value);
}

void ObjectWriter3D::setIndex(core::Json& object, std::string_view key, const std::optional<std::size_t>& index) {
    if (!index) {
        object.erase(key);
        return;
    }

    object[key] = *index;
}

void ObjectWriter3D::setIndices(core::Json& object, std::string_view key, const std::vector<std::size_t>& indices) {
    set(object, key, indices, core::Json::array());
}

void ObjectWriter3D::setName(core::Json& object, const std::string& name) {
    set(object, "name", name, "");
}

core::Json ObjectWriter3D::copyExtensions(const core::Json& extensions) {
    return extensions.is_object() ? extensions : core::Json::object();
}

core::Json* ObjectWriter3D::open(core::Json& extensions, std::string_view name, bool used) {
    if (!used) {
        extensions.erase(name);
        return nullptr;
    }

    core::Json& data = extensions[name];
    if (!data.is_object()) {
        data = core::Json::object();
    }

    return &data;
}

void ObjectWriter3D::finish(core::Json& object, core::Json extensions, const core::Json& extras) {
    if (!extras.is_null()) {
        object["extras"] = extras;
    }

    if (extensions.empty()) {
        return;
    }

    for (const auto& [name, data] : extensions.items()) {
        addExtension(name);
        collect(data);
    }

    object["extensions"] = std::move(extensions);
}

void ObjectWriter3D::addExtension(std::string_view name) {
    names.emplace(name);
}

void ObjectWriter3D::collect(const core::Json& value) {
    if (!value.is_structured()) {
        return;
    }

    for (const auto& [key, held] : value.items()) {
        // The extras belong to the app, so nothing in them is an extension.
        if (value.is_object() && key == "extras") {
            continue;
        }

        if (value.is_object() && key == "extensions" && held.is_object()) {
            for (const auto& [name, data] : held.items()) {
                addExtension(name);
            }
        }

        collect(held);
    }
}

} // namespace haylen::gltf
