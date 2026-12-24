#include "3d/graphics/ToneVariants3D.hpp"

#include <cstddef>

namespace haylen::graphics3d {

// The features of a variant of a tone mapping, which its bits pick from `kOutputFeatures` in their order.
std::span<const std::string_view> ToneVariants3D::getOutputFeatures(unsigned variant, std::array<std::string_view, kOutputFeatures.size()>& features) noexcept {
    std::size_t count = 0;
    for (std::size_t index = 0; index < kOutputFeatures.size(); ++index) {
        if ((variant & (1U << index)) != 0) {
            features[count++] = kOutputFeatures[index];
        }
    }

    return std::span<const std::string_view>(features.data(), count);
}

// The variant of the tone mapping of a view: the bits of its color table, its automatic exposure, the added light that it keeps, the layer of the light of a pair of eyes that it shows and the light of its surfaces without tone mapping, in the order of `kOutputFeatures`.
unsigned ToneVariants3D::getOutputVariant(const ViewState3D& view) noexcept {
    return (view.camera.post.grading.lut.isValid() ? 1U : 0U) | (view.adapts ? 2U : 0U) | (view.additive.isValid() ? 4U : 0U) | (view.eyeLayer >= 0 ? kLayerOutput : 0U) | (view.untoned.isValid() ? kUntonedOutput : 0U);
}

} // namespace haylen::graphics3d
