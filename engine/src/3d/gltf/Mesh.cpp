#include "haylen/3d/gltf/Mesh.hpp"

#include <algorithm>
#include <format>
#include <string>

namespace haylen::gltf {

std::optional<std::size_t> Mesh::Attribute::find(std::span<const Attribute> attributes, std::string_view attribute) noexcept {
    const auto found = std::ranges::lower_bound(attributes, attribute, {}, &Attribute::name);
    if (found == attributes.end() || found->name != attribute) {
        return std::nullopt;
    }

    return found->accessor;
}

std::optional<std::size_t> Mesh::Primitive::findAttribute(std::string_view attribute) const noexcept {
    return Attribute::find(attributes, attribute);
}

std::optional<std::size_t> Mesh::Primitive::findMaterial(std::size_t variant) const noexcept {
    for (const VariantMaterial& mapping : variantMaterials) {
        if (std::ranges::find(mapping.variants, variant) != mapping.variants.end()) {
            return mapping.material;
        }
    }

    return material;
}

std::string Mesh::Primitive::GaussianSplatting::getCoefficient(int level, int coefficient) {
    return std::format("{}SH_DEGREE_{}_COEF_{}", kPrefix, level, coefficient);
}

std::size_t Mesh::getTargetCount() const noexcept {
    for (const Primitive& primitive : primitives) {
        if (!primitive.targets.empty()) {
            return primitive.targets.size();
        }
    }

    return 0;
}

} // namespace haylen::gltf
