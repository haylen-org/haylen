#include "haylen/3d/graphics/Copies3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Copies3D::check() const {
    const std::size_t count = transforms.size();
    checkCount(count);
    checkList(tints.size(), count, "tint");
    checkList(customData.size(), count, "custom data");
    checkList(visible.size(), count, "visibility");
    checkList(lightMapPlaces.size(), count, "light map place");
    checkAttributeCount(attributes.size(), count);

    const bool finiteMatrices = std::ranges::all_of(transforms, [](const math::Mat4& matrix) { return isFinite(std::span<const float>(matrix.values)); });
    const bool finiteTints = std::ranges::all_of(tints, [](math::Color tint) { return isFinite(math::Vec4{tint.r, tint.g, tint.b, tint.a}); });
    const bool finiteVectors = std::ranges::all_of(customData, [](math::Vec4 value) { return isFinite(value); }) && std::ranges::all_of(attributes, [](math::Vec4 value) { return isFinite(value); });
    if (!finiteMatrices || !finiteTints || !finiteVectors) {
        throw std::invalid_argument("The copies of a batch must hold finite numbers.");
    }

    std::ranges::for_each(lightMapPlaces, &Copies3D::checkLightMapPlace);
}

void Copies3D::read(std::span<const float> matrices, const Floats& floats) {
    if (matrices.size() % 16 != 0) {
        throw std::invalid_argument(std::format("A batch takes 16 floats for each copy, and {} floats are no whole number of copies.", matrices.size()));
    }

    const std::size_t count = matrices.size() / 16;
    checkCount(count);
    checkFloats(floats.tints.size(), count, 4, "tint");
    checkFloats(floats.customData.size(), count, 4, "custom data");
    checkFloats(floats.lightMapPlaces.size(), count, 4, "light map place");
    checkList(floats.visible.size(), count, "visibility");
    if (floats.attributes.size() % 4 != 0) {
        throw std::invalid_argument(std::format("An attribute of a copy takes 4 floats, and {} floats are no whole number of attributes.", floats.attributes.size()));
    }

    checkAttributeCount(floats.attributes.size() / 4, count);
    if (!isFinite(matrices) || !isFinite(floats.tints) || !isFinite(floats.customData) || !isFinite(floats.attributes)) {
        throw std::invalid_argument("The copies of a batch must hold finite numbers.");
    }

    for (std::size_t copy = 0; copy < floats.lightMapPlaces.size() / 4; ++copy) {
        const std::span<const float> place = floats.lightMapPlaces.subspan(copy * 4, 4);
        checkLightMapPlace({place[0], place[1], place[2], place[3]});
    }

    transforms.resize(count);
    for (std::size_t copy = 0; copy < count; ++copy) {
        std::ranges::copy(matrices.subspan(copy * 16, 16), transforms[copy].values.begin());
    }

    tints.resize(floats.tints.size() / 4);
    for (std::size_t copy = 0; copy < tints.size(); ++copy) {
        const std::span<const float> tint = floats.tints.subspan(copy * 4, 4);
        tints[copy] = {tint[0], tint[1], tint[2], tint[3]};
    }

    readVectors(floats.customData, customData);
    readVectors(floats.attributes, attributes);
    readVectors(floats.lightMapPlaces, lightMapPlaces);
    visible.resize(floats.visible.size());
    std::ranges::transform(floats.visible, visible.begin(), [](float value) { return static_cast<std::uint8_t>(value != 0.0F ? 1 : 0); });
}

void Copies3D::clear() noexcept {
    transforms.clear();
    tints.clear();
    customData.clear();
    attributes.clear();
    lightMapPlaces.clear();
    visible.clear();
}

void Copies3D::checkAttributes(std::span<const math::Vec4> values) {
    if (values.size() > kMaxAttributes) {
        throw std::invalid_argument(std::format("A mesh instance takes at most {} attributes, not {}.", kMaxAttributes, values.size()));
    }

    if (!std::ranges::all_of(values, [](math::Vec4 value) { return isFinite(value); })) {
        throw std::invalid_argument("The attributes of a mesh instance must hold finite numbers.");
    }
}

void Copies3D::checkLightMapPlace(math::Vec4 value) {
    if (!isFinite(value) || value.z < 0.0F || value.w < 0.0F) {
        throw std::invalid_argument("The place of a mesh instance in its light map takes finite numbers and a size of 0 or more.");
    }
}

void Copies3D::checkCount(std::size_t count) {
    if (count > kMaxCount) {
        throw std::invalid_argument(std::format("A batch holds at most {} copies, not {}.", kMaxCount, count));
    }
}

void Copies3D::checkList(std::size_t size, std::size_t count, std::string_view name) {
    if (size != 0 && size != count) {
        throw std::invalid_argument(std::format("A batch takes the {} of every copy or of none, {} against {} copies.", name, size, count));
    }
}

void Copies3D::checkFloats(std::size_t size, std::size_t count, std::size_t floats, std::string_view name) {
    if (size != 0 && size != count * floats) {
        throw std::invalid_argument(std::format("A batch takes {} floats of {} for each copy or none, {} floats against {} copies.", floats, name, size, count));
    }
}

void Copies3D::checkAttributeCount(std::size_t size, std::size_t count) {
    if (size != 0 && (count == 0 || size % count != 0)) {
        throw std::invalid_argument(std::format("A batch takes the same count of attributes for every copy, and {} attributes do not divide among {} copies.", size, count));
    }

    if (size > count * kMaxAttributes) {
        throw std::invalid_argument(std::format("A copy of a batch takes at most {} attributes, not {}.", kMaxAttributes, size / count));
    }
}

void Copies3D::readVectors(std::span<const float> values, std::vector<math::Vec4>& vectors) {
    vectors.resize(values.size() / 4);
    for (std::size_t index = 0; index < vectors.size(); ++index) {
        const std::span<const float> vector = values.subspan(index * 4, 4);
        vectors[index] = {vector[0], vector[1], vector[2], vector[3]};
    }
}

bool Copies3D::isFinite(math::Vec4 value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) && std::isfinite(value.w);
}

bool Copies3D::isFinite(std::span<const float> values) noexcept {
    return std::ranges::all_of(values, [](float value) { return std::isfinite(value); });
}

} // namespace haylen::graphics3d
