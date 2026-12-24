#include "3d/gltf/PointerRange3D.hpp"

#include <cmath>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::gltf {

std::optional<PointerRange3D> PointerRange3D::find(GltfAnimationPointer3D::Property property) noexcept {
    using Property = GltfAnimationPointer3D::Property;
    switch (property) {
    case Property::MetallicFactor:
    case Property::RoughnessFactor:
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
        return PointerRange3D{.min = 0.0F, .max = 1.0F, .words = "lie from 0 to 1"};
    case Property::BaseColorFactor:
    case Property::AlphaCutoff:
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
    case Property::Color:
    case Property::Intensity:
    case Property::OrthographicZnear:
        return PointerRange3D{.min = 0.0F, .words = "be 0 or more"};
    case Property::Ior:
    case Property::IridescenceIor:
        return PointerRange3D{.min = 1.0F, .words = "be 1 or more"};
    case Property::AttenuationDistance:
    case Property::Range:
    case Property::OrthographicYmag:
    case Property::OrthographicZfar:
    case Property::PerspectiveZnear:
    case Property::PerspectiveZfar:
        return PointerRange3D{.min = std::numeric_limits<float>::min(), .words = "be above 0"};
    case Property::SpotInnerConeAngle:
    case Property::SpotOuterConeAngle:
        return PointerRange3D{.min = 0.0F, .max = math::AngleLimit::quarterTurn().getWritten(), .words = "lie from 0 to pi / 2"};
    case Property::PerspectiveYfov:
        return PointerRange3D{.min = std::numeric_limits<float>::min(), .max = std::nextafter(math::Math::kPi, 0.0F), .words = "lie between 0 and pi, without either end"};
    case Property::ScatterAnisotropy:
        return PointerRange3D{.min = std::nextafter(-1.0F, 0.0F), .max = std::nextafter(1.0F, 0.0F), .words = "lie between -1 and 1, without either end"};
    default:
        return std::nullopt;
    }
}

std::optional<float> PointerRange3D::findOutside(std::span<const float> values, std::size_t components, bool cubicSpline) const noexcept {
    for (std::size_t place = 0; place < values.size(); ++place) {
        const bool tangent = cubicSpline && place / components % 3 != 1;
        if (!tangent && !(values[place] >= min && values[place] <= max)) {
            return values[place];
        }
    }

    return std::nullopt;
}

} // namespace haylen::gltf
