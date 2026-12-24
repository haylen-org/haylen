#include "3d/gltf/PointerRange.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::gltf {

std::optional<PointerRange> PointerRange::find(AnimationPointer::Property property) noexcept {
    using Property = AnimationPointer::Property;
    switch (property) {
    case Property::MetallicFactor:
    case Property::RoughnessFactor:
    case Property::AlphaCutoff:
    case Property::OcclusionStrength:
    case Property::TransmissionFactor:
    case Property::ClearcoatFactor:
    case Property::ClearcoatRoughnessFactor:
    case Property::SpecularFactor:
    case Property::SheenRoughnessFactor:
    case Property::IridescenceFactor:
    case Property::AnisotropyStrength:
    case Property::DiffuseTransmissionFactor:
    case Property::ScatterStrengthFactor:
    case Property::RetroreflectionFactor:
        return PointerRange{.min = 0.0F, .max = 1.0F, .words = "lie from 0 to 1"};
    case Property::BaseColorFactor:
    case Property::EmissiveFactor:
    case Property::EmissiveStrength:
    case Property::Dispersion:
    case Property::ThicknessFactor:
    case Property::AttenuationColor:
    case Property::SpecularColorFactor:
    case Property::SheenColorFactor:
    case Property::IridescenceThicknessMinimum:
    case Property::IridescenceThicknessMaximum:
    case Property::DiffuseTransmissionColorFactor:
    case Property::MultiscatterColorFactor:
        return PointerRange{.min = 0.0F, .words = "be 0 or more"};
    case Property::Ior:
    case Property::IridescenceIor:
        return PointerRange{.min = 1.0F, .words = "be 1 or more"};
    case Property::AttenuationDistance:
        return PointerRange{.min = std::numeric_limits<float>::min(), .words = "be above 0"};
    case Property::ScatterAnisotropy:
        return PointerRange{.min = std::nextafter(-1.0F, 0.0F), .max = std::nextafter(1.0F, 0.0F), .words = "lie between -1 and 1, without either end"};
    default:
        return std::nullopt;
    }
}

void PointerRange::clamp(std::span<float> values) const noexcept {
    for (float& value : values) {
        value = std::clamp(value, min, max);
    }
}

std::optional<float> PointerRange::findOutside(std::span<const float> values, std::size_t components, bool cubicSpline) const noexcept {
    for (std::size_t place = 0; place < values.size(); ++place) {
        const bool tangent = cubicSpline && place / components % 3 != 1;
        if (!tangent && !(values[place] >= min && values[place] <= max)) {
            return values[place];
        }
    }

    return std::nullopt;
}

} // namespace haylen::gltf
