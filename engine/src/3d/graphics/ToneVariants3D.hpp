#pragma once

#include <array>
#include <span>
#include <string_view>

#include "3d/graphics/ViewState3D.hpp"

namespace haylen::graphics3d {

// The variants that the shader of every tone mapping holds, which the output of a view picks from.
class ToneVariants3D final {
    ToneVariants3D() = delete;

  public:
    // The features of the variants of every tone mapping in the order of `haylen/3d/output3d.glsl`: a color table, an automatic exposure, the light that the blended surfaces of a view that clears only its depth add to what lies behind it, the light of an eye of a view of two eyes, which a layer of an image of two layers holds, and the light of the surfaces without tone mapping, which the output lays over the toned light, which the bits of a variant pick in that order.
    static constexpr std::array<std::string_view, 5> kOutputFeatures{"lut", "auto", "additive", "layer", "untoned"};
    static constexpr unsigned kLayerOutput = 8;
    static constexpr unsigned kUntonedOutput = 16;
    static constexpr unsigned kOutputVariants = 1U << kOutputFeatures.size();

    [[nodiscard]] static unsigned getOutputVariant(const ViewState3D& view) noexcept;
    [[nodiscard]] static std::span<const std::string_view> getOutputFeatures(unsigned variant, std::array<std::string_view, kOutputFeatures.size()>& features) noexcept;
};

} // namespace haylen::graphics3d
